/*
 * Clean-room Win11 parity exports for msvcp60.dll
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

#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

#include "msvcp.h"
#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msvcp);

/* =========================================================================
 * External declarations from msvcp90 parent sources & msvcp60 local sources
 * ========================================================================= */

extern const DWORD _FInf;
extern const ULONGLONG _Inf;
extern const DWORD _FNan;
extern const ULONGLONG _Nan;

extern const vtable_ptr type_info_vtable;
extern const vtable_ptr exception_vtable;
extern const vtable_ptr logic_error_vtable;
extern const vtable_ptr runtime_error_vtable;
extern const vtable_ptr locale_facet_vtable;

extern void (CDECL *_Raise_handler)(const void*);

short __cdecl _Exp(double *x, double y, int scale);
short __cdecl _FExp(float *x, float y, short scale);

complex_float* __thiscall complex_float_mult_assign(complex_float*, const complex_float*);
complex_float* __thiscall complex_float_add_assign(complex_float*, const complex_float*);
complex_float* __thiscall complex_float_sub_assign(complex_float*, const complex_float*);
complex_float* __thiscall complex_float_div_assign(complex_float*, const complex_float*);
complex_double* __thiscall complex_double_mult_assign(complex_double*, const complex_double*);
complex_double* __thiscall complex_double_add_assign(complex_double*, const complex_double*);
complex_double* __thiscall complex_double_sub_assign(complex_double*, const complex_double*);
complex_double* __thiscall complex_double_div_assign(complex_double*, const complex_double*);

typedef struct {
    exception e;
    basic_string_char str;
} logic_error;

typedef struct {
    exception e;
    basic_string_char str;
} runtime_error;

exception* __thiscall MSVCP_exception_ctor(exception*, const char*);
exception* __thiscall exception_copy_ctor(exception*, const exception*);
void __thiscall MSVCP_exception_dtor(exception*);
const char* __thiscall MSVCP_exception_what(exception*);

logic_error* __thiscall MSVCP_logic_error_ctor(logic_error*, const char*);
logic_error* __thiscall logic_error_copy_ctor(logic_error*, const logic_error*);
void __thiscall MSVCP_logic_error_dtor(logic_error*);
void* __thiscall MSVCP_logic_error_vector_dtor(logic_error*, unsigned int);
const char* __thiscall MSVCP_logic_error_what(logic_error*);

runtime_error* __thiscall MSVCP_runtime_error_ctor_bstr(runtime_error*, const basic_string_char*);
runtime_error* __thiscall runtime_error_copy_ctor(runtime_error*, const runtime_error*);
void __thiscall MSVCP_runtime_error_dtor(runtime_error*);
void* __thiscall MSVCP_runtime_error_vector_dtor(runtime_error*, unsigned int);
const char* __thiscall MSVCP_runtime_error_what(runtime_error*);

typedef struct {
    _Lockit lock;
    basic_string_char days;
    basic_string_char months;
    basic_string_char oldlocname;
    basic_string_char newlocname;
} _Locinfo;

_Locinfo* __thiscall _Locinfo_ctor(_Locinfo*);
_Locinfo* __thiscall _Locinfo_ctor_cstr(_Locinfo*, const char*);
void __thiscall _Locinfo_dtor(_Locinfo*);
_Cvtvec* __thiscall _Locinfo__Getcvt(const _Locinfo*, _Cvtvec*);
const struct lconv* __thiscall _Locinfo__Getlconv(const _Locinfo*);

locale_facet* __thiscall locale_facet_ctor_refs(locale_facet*, size_t);
void __thiscall locale_facet_dtor(locale_facet*);
locale_facet* __thiscall locale_facet_vector_dtor(locale_facet*, unsigned int);
const locale_facet* __thiscall locale__Getfacet(const locale*, size_t);
size_t __thiscall locale_id_operator_size_t(locale_id*);

typedef struct {
    locale_facet facet;
    const char *grouping;
    char dp;
    char sep;
    const char *false_name;
    const char *true_name;
} numpunct_char;

typedef struct {
    locale_facet facet;
    const char *grouping;
    wchar_t dp;
    wchar_t sep;
    const wchar_t *false_name;
    const wchar_t *true_name;
} numpunct_wchar;

extern locale_id numpunct_char_id;
extern locale_id numpunct_short_id;

numpunct_char* __thiscall numpunct_char_ctor_locinfo(numpunct_char*, const _Locinfo*, size_t, bool);
void __thiscall numpunct_char__Init(numpunct_char*, const _Locinfo*, bool);
char __thiscall numpunct_char_decimal_point(const numpunct_char*);
char __thiscall numpunct_char_thousands_sep(const numpunct_char*);
basic_string_char* __thiscall numpunct_char_grouping(const numpunct_char*, basic_string_char*);

numpunct_wchar* __thiscall numpunct_short_ctor_locinfo(numpunct_wchar*, const _Locinfo*, size_t, bool);
void __thiscall numpunct_wchar__Init(numpunct_wchar*, const _Locinfo*, bool);
wchar_t __thiscall numpunct_wchar_decimal_point(const numpunct_wchar*);
wchar_t __thiscall numpunct_wchar_thousands_sep(const numpunct_wchar*);
basic_string_char* __thiscall numpunct_wchar_grouping(const numpunct_wchar*, basic_string_char*);

typedef struct {
    LCID handle;
    unsigned page;
} _Collvec;

typedef struct {
    locale_facet facet;
    _Collvec coll;
} collate;

extern locale_id collate_char_id;
int __thiscall collate_char_compare(const collate*, const char*, const char*, const char*, const char*);

int __cdecl num_get_char__Getffld(const num_get*, char*, istreambuf_iterator_char*, istreambuf_iterator_char*, const locale*);
int __cdecl num_get_short__Getffld(const num_get*, char*, istreambuf_iterator_wchar*, istreambuf_iterator_wchar*, const locale*);
int __cdecl num_get_char__Getifld(const num_get*, char*, istreambuf_iterator_char*, istreambuf_iterator_char*, int, const locale*);
int __cdecl num_get_short__Getifld(const num_get*, char*, istreambuf_iterator_wchar*, istreambuf_iterator_wchar*, int, const locale*);

char* __cdecl num_put_char__Ffmt(const num_put*, char*, char, int);
char* __cdecl num_put_wchar__Ffmt(const num_put*, char*, char, int);
char* __cdecl num_put_char__Ifmt(const num_put*, char*, const char*, int);
char* __cdecl num_put_wchar__Ifmt(const num_put*, char*, const char*, int);
ostreambuf_iterator_char* __cdecl num_put_char__Iput(const num_put*, ostreambuf_iterator_char*,
        ostreambuf_iterator_char, ios_base*, char, char*, size_t);
ostreambuf_iterator_wchar* __cdecl num_put_short__Iput(const num_put*, ostreambuf_iterator_wchar*,
        ostreambuf_iterator_wchar, ios_base*, wchar_t, char*, size_t);
ostreambuf_iterator_char* __cdecl num_put_char__Put(const num_put*, ostreambuf_iterator_char*,
        ostreambuf_iterator_char, const char*, size_t);
ostreambuf_iterator_wchar* __cdecl num_put_wchar__Put(const num_put*, ostreambuf_iterator_wchar*,
        ostreambuf_iterator_wchar, const wchar_t*, size_t);
ostreambuf_iterator_char* __cdecl num_put_char__Putc(const num_put*, ostreambuf_iterator_char*,
        ostreambuf_iterator_char, const char*, size_t);
ostreambuf_iterator_wchar* __cdecl num_put_wchar__Putc(const num_put*, ostreambuf_iterator_wchar*,
        ostreambuf_iterator_wchar, const char*, size_t);
ostreambuf_iterator_char* __cdecl num_put_char__Rep(const num_put*, ostreambuf_iterator_char*,
        ostreambuf_iterator_char, char, size_t);
ostreambuf_iterator_wchar* __cdecl num_put_wchar__Rep(const num_put*, ostreambuf_iterator_wchar*,
        ostreambuf_iterator_wchar, wchar_t, size_t);

typedef struct {
    locale_facet facet;
    const char *days;
    const char *months;
    int dateorder;
    _Cvtvec cvt;
} time_get_char;

typedef struct {
    locale_facet facet;
    const wchar_t *days;
    const wchar_t *months;
    int dateorder;
    _Cvtvec cvt;
} time_get_wchar;

int __cdecl time_get_char__Getint(const time_get_char*, istreambuf_iterator_char*,
        istreambuf_iterator_char*, int, int, int*);
int __cdecl time_get_wchar__Getint(const time_get_wchar*, istreambuf_iterator_wchar*,
        istreambuf_iterator_wchar*, int, int, int*);

int __cdecl _Mbrtowc(wchar_t*, const char*, size_t, int*, const _Cvtvec*);
int __cdecl _Wcrtomb(char*, wchar_t, int*, const _Cvtvec*);

basic_string_wchar* __thiscall basic_string_wchar_copy_ctor(basic_string_wchar*, const basic_string_wchar*);

/* =========================================================================
 * 1. C Math Exports & Static Data Constants
 * ========================================================================= */

const float  _FRteps = 0.000244140625f;          /* 2^-12 */
const float  _FXbig  = 8.0f;
const double _Rteps  = 7.450580596923828e-09;    /* 2^-27 */
const double _Xbig   = 18.0;
const double _LRteps = 7.450580596923828e-09;    /* 2^-27 */
const double _LXbig  = 18.0;

const float  std_log_complex_float__Cl  = 1.428606765330187e-6f;
const double std_log_complex_double__Cl = 1.4286068203094173e-6;
const float  std_log_complex_float__Cm  = 22713.0f / 32768.0f;
const double std_log_complex_double__Cm = 22713.0 / 32768.0;

const float  std__Fabs_float__R2  = 1.4142135381698608f;
const double std__Fabs_double__R2 = 1.4142135623730951;
const float  std__Fabs_float__Xh  = 2.4142f;
const double std__Fabs_double__Xh = 2.4142;
const float  std__Fabs_float__Xl  = 1.3562373169406783e-5f;
const double std__Fabs_double__Xl = 1.3562373095048801e-5;

const short *ctype_char__Cltab = NULL;
const char std_nothrow = 0;

const bool moneypunct_intl_true  = TRUE;
const bool moneypunct_intl_false = FALSE;

short __cdecl _Dnorm(unsigned short *ps)
{
    short xchar = 1;
    unsigned short sign = ps[3] & 0x8000;

    ps[3] &= 0x000f;
    if (!ps[3] && !ps[2] && !ps[1] && !ps[0])
    {
        ps[3] = sign;
        return 0;
    }

    while (ps[3] == 0)
    {
        ps[3] = ps[2];
        ps[2] = ps[1];
        ps[1] = ps[0];
        ps[0] = 0;
        xchar -= 16;
    }
    while (ps[3] < 0x0010)
    {
        ps[3] = (unsigned short)((ps[3] << 1) | (ps[2] >> 15));
        ps[2] = (unsigned short)((ps[2] << 1) | (ps[1] >> 15));
        ps[1] = (unsigned short)((ps[1] << 1) | (ps[0] >> 15));
        ps[0] = (unsigned short)(ps[0] << 1);
        xchar--;
    }
    while (ps[3] >= 0x0020)
    {
        ps[0] = (unsigned short)((ps[0] >> 1) | (ps[1] << 15));
        ps[1] = (unsigned short)((ps[1] >> 1) | (ps[2] << 15));
        ps[2] = (unsigned short)((ps[2] >> 1) | (ps[3] << 15));
        ps[3] = (unsigned short)(ps[3] >> 1);
        xchar++;
    }
    ps[3] |= sign;
    return xchar;
}

short __cdecl _FDnorm(unsigned short *ps)
{
    short xchar = 1;
    unsigned short sign = ps[1] & 0x8000;

    ps[1] &= 0x007f;
    if (!ps[1] && !ps[0])
    {
        ps[1] = sign;
        return 0;
    }

    while (ps[1] == 0)
    {
        ps[1] = ps[0];
        ps[0] = 0;
        xchar -= 16;
    }
    while (ps[1] < 0x0080)
    {
        ps[1] = (unsigned short)((ps[1] << 1) | (ps[0] >> 15));
        ps[0] = (unsigned short)(ps[0] << 1);
        xchar--;
    }
    while (ps[1] >= 0x0100)
    {
        ps[0] = (unsigned short)((ps[0] >> 1) | (ps[1] << 15));
        ps[1] = (unsigned short)(ps[1] >> 1);
        xchar++;
    }
    ps[1] |= sign;
    return xchar;
}

short __cdecl _LExp(double *px, double y, short eoff)
{
    return _Exp(px, y, eoff);
}

double __cdecl _Poly(double x, const double *tab, int n)
{
    double y = *tab;
    while (--n >= 0)
        y = y * x + *++tab;
    return y;
}

double __cdecl _LPoly(double x, const double *tab, int n)
{
    return _Poly(x, tab, n);
}

/* =========================================================================
 * 2. Complex Free-Function Compound Assign & _Ctr<T> Static Helpers
 * ========================================================================= */

complex_float* __cdecl complex_float_mult_assign_cdecl(complex_float *lhs, const complex_float *rhs)
{
    return complex_float_mult_assign(lhs, rhs);
}

complex_float* __cdecl complex_float_add_assign_cdecl(complex_float *lhs, const complex_float *rhs)
{
    return complex_float_add_assign(lhs, rhs);
}

complex_float* __cdecl complex_float_sub_assign_cdecl(complex_float *lhs, const complex_float *rhs)
{
    return complex_float_sub_assign(lhs, rhs);
}

complex_float* __cdecl complex_float_div_assign_cdecl(complex_float *lhs, const complex_float *rhs)
{
    return complex_float_div_assign(lhs, rhs);
}

complex_double* __cdecl complex_double_mult_assign_cdecl(complex_double *lhs, const complex_double *rhs)
{
    return complex_double_mult_assign(lhs, rhs);
}

complex_double* __cdecl complex_double_add_assign_cdecl(complex_double *lhs, const complex_double *rhs)
{
    return complex_double_add_assign(lhs, rhs);
}

complex_double* __cdecl complex_double_sub_assign_cdecl(complex_double *lhs, const complex_double *rhs)
{
    return complex_double_sub_assign(lhs, rhs);
}

complex_double* __cdecl complex_double_div_assign_cdecl(complex_double *lhs, const complex_double *rhs)
{
    return complex_double_div_assign(lhs, rhs);
}

short __cdecl _Ctr_float__Exp(float *px, float y, short eoff)
{
    return _FExp(px, y, eoff);
}

short __cdecl _Ctr_double__Exp(double *px, double y, short eoff)
{
    return _Exp(px, y, eoff);
}

float __cdecl _Ctr_float__Infv(float unused)
{
    return *(const float*)&_FInf;
}

double __cdecl _Ctr_double__Infv(double unused)
{
    return *(const double*)&_Inf;
}

float __cdecl _Ctr_float__Nanv(float unused)
{
    return *(const float*)&_FNan;
}

double __cdecl _Ctr_double__Nanv(double unused)
{
    return *(const double*)&_Nan;
}

bool __cdecl _Ctr_float__Isinf(float x)
{
    int c = _fpclass(x);
    return c == _FPCLASS_NINF || c == _FPCLASS_PINF;
}

bool __cdecl _Ctr_double__Isinf(double x)
{
    int c = _fpclass(x);
    return c == _FPCLASS_NINF || c == _FPCLASS_PINF;
}

bool __cdecl _Ctr_float__Isnan(float x)
{
    return !!_isnan(x);
}

bool __cdecl _Ctr_double__Isnan(double x)
{
    return !!_isnan(x);
}

float __cdecl _Ctr_float_atan2(float y, float x)
{
    return (float)atan2(y, x);
}

double __cdecl _Ctr_double_atan2(double y, double x)
{
    return atan2(y, x);
}

float __cdecl _Ctr_float_cos(float x)
{
    return (float)cos(x);
}

double __cdecl _Ctr_double_cos(double x)
{
    return cos(x);
}

float __cdecl _Ctr_float_exp(float x)
{
    return (float)exp(x);
}

double __cdecl _Ctr_double_exp(double x)
{
    return exp(x);
}

float __cdecl _Ctr_float_ldexp(float x, int e)
{
    return (float)ldexp(x, e);
}

double __cdecl _Ctr_double_ldexp(double x, int e)
{
    return ldexp(x, e);
}

float __cdecl _Ctr_float_log(float x)
{
    return (float)log(x);
}

double __cdecl _Ctr_double_log(double x)
{
    return log(x);
}

float __cdecl _Ctr_float_pow(float x, float y)
{
    return (float)pow(x, y);
}

double __cdecl _Ctr_double_pow(double x, double y)
{
    return pow(x, y);
}

float __cdecl _Ctr_float_sin(float x)
{
    return (float)sin(x);
}

double __cdecl _Ctr_double_sin(double x)
{
    return sin(x);
}

float __cdecl _Ctr_float_sqrt(float x)
{
    return (float)sqrt(x);
}

double __cdecl _Ctr_double_sqrt(double x)
{
    return sqrt(x);
}

/* =========================================================================
 * 3. Missing Exception Classes
 *    (bad_exception, bad_typeid, __non_rtti_object,
 *     domain_error, overflow_error, underflow_error)
 * ========================================================================= */

extern const vtable_ptr bad_exception_vtable;
extern const vtable_ptr bad_typeid_vtable;
extern const vtable_ptr non_rtti_object_vtable;
extern const vtable_ptr domain_error_vtable;
extern const vtable_ptr overflow_error_vtable;
extern const vtable_ptr underflow_error_vtable;

/* Local base RTTI / CXX descriptors (safe on both i386 and x86_64) */
typedef exception extra_exception;
DEFINE_THISCALL_WRAPPER(extra_exception_copy_ctor, 8)
extra_exception* __thiscall extra_exception_copy_ctor(extra_exception *this, const extra_exception *rhs)
{
    return exception_copy_ctor(this, rhs);
}
DEFINE_RTTI_DATA(extra_exception, 0, ".?AVexception@@")
DEFINE_CXX_TYPE(extra_exception, MSVCP_exception_dtor)

typedef logic_error extra_logic_error;
DEFINE_THISCALL_WRAPPER(extra_logic_error_copy_ctor, 8)
extra_logic_error* __thiscall extra_logic_error_copy_ctor(extra_logic_error *this, const extra_logic_error *rhs)
{
    return logic_error_copy_ctor(this, rhs);
}
DEFINE_RTTI_DATA(extra_logic_error, 0, ".?AVlogic_error@@", extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(extra_logic_error, MSVCP_logic_error_dtor, extra_exception_cxx_type_info)

typedef runtime_error extra_runtime_error;
DEFINE_THISCALL_WRAPPER(extra_runtime_error_copy_ctor, 8)
extra_runtime_error* __thiscall extra_runtime_error_copy_ctor(extra_runtime_error *this, const extra_runtime_error *rhs)
{
    return runtime_error_copy_ctor(this, rhs);
}
DEFINE_RTTI_DATA(extra_runtime_error, 0, ".?AVruntime_error@@", extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(extra_runtime_error, MSVCP_runtime_error_dtor, extra_exception_cxx_type_info)

DEFINE_RTTI_DATA(extra_locale_facet, 0, ".?AVfacet@locale@std@@")

/* --- bad_exception --- */
typedef exception bad_exception;

DEFINE_THISCALL_WRAPPER(MSVCP_bad_exception_ctor, 8)
bad_exception* __thiscall MSVCP_bad_exception_ctor(bad_exception *this, const char *name)
{
    TRACE("(%p %s)\n", this, debugstr_a(name));
    MSVCP_exception_ctor(this, name);
    this->vtable = &bad_exception_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_exception_default_ctor, 4)
void __thiscall MSVCP_bad_exception_default_ctor(bad_exception *this)
{
    MSVCP_bad_exception_ctor(this, "bad exception");
}

DEFINE_THISCALL_WRAPPER(bad_exception_copy_ctor, 8)
bad_exception* __thiscall bad_exception_copy_ctor(bad_exception *this, const bad_exception *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    exception_copy_ctor(this, rhs);
    this->vtable = &bad_exception_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_exception_dtor, 4)
void __thiscall MSVCP_bad_exception_dtor(bad_exception *this)
{
    TRACE("(%p)\n", this);
    MSVCP_exception_dtor(this);
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_exception_vector_dtor, 8)
void* __thiscall MSVCP_bad_exception_vector_dtor(bad_exception *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            MSVCP_bad_exception_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        MSVCP_bad_exception_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_exception_assign, 8)
bad_exception* __thiscall MSVCP_bad_exception_assign(bad_exception *this, const bad_exception *rhs)
{
    if (this != rhs)
    {
        MSVCP_bad_exception_dtor(this);
        bad_exception_copy_ctor(this, rhs);
    }
    return this;
}

DEFINE_RTTI_DATA(bad_exception, 0, ".?AVbad_exception@std@@", extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(bad_exception, MSVCP_bad_exception_dtor, extra_exception_cxx_type_info)

DEFINE_THISCALL_WRAPPER(MSVCP_bad_exception__Doraise, 4)
void __thiscall MSVCP_bad_exception__Doraise(const bad_exception *this)
{
    if (_Raise_handler) _Raise_handler(this);
    _CxxThrowException((void*)this, &bad_exception_exception_type);
}

/* --- bad_typeid --- */
typedef exception bad_typeid;

DEFINE_THISCALL_WRAPPER(MSVCP_bad_typeid_ctor, 8)
bad_typeid* __thiscall MSVCP_bad_typeid_ctor(bad_typeid *this, const char *name)
{
    TRACE("(%p %s)\n", this, debugstr_a(name));
    MSVCP_exception_ctor(this, name);
    this->vtable = &bad_typeid_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_typeid_default_ctor, 4)
void __thiscall MSVCP_bad_typeid_default_ctor(bad_typeid *this)
{
    MSVCP_bad_typeid_ctor(this, "bad typeid");
}

DEFINE_THISCALL_WRAPPER(bad_typeid_copy_ctor, 8)
bad_typeid* __thiscall bad_typeid_copy_ctor(bad_typeid *this, const bad_typeid *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    exception_copy_ctor(this, rhs);
    this->vtable = &bad_typeid_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_typeid_dtor, 4)
void __thiscall MSVCP_bad_typeid_dtor(bad_typeid *this)
{
    TRACE("(%p)\n", this);
    MSVCP_exception_dtor(this);
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_typeid_vector_dtor, 8)
void* __thiscall MSVCP_bad_typeid_vector_dtor(bad_typeid *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            MSVCP_bad_typeid_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        MSVCP_bad_typeid_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_bad_typeid_assign, 8)
bad_typeid* __thiscall MSVCP_bad_typeid_assign(bad_typeid *this, const bad_typeid *rhs)
{
    if (this != rhs)
    {
        MSVCP_bad_typeid_dtor(this);
        bad_typeid_copy_ctor(this, rhs);
    }
    return this;
}

DEFINE_RTTI_DATA(bad_typeid, 0, ".?AVbad_typeid@std@@", extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(bad_typeid, MSVCP_bad_typeid_dtor, extra_exception_cxx_type_info)

DEFINE_THISCALL_WRAPPER(MSVCP_bad_typeid__Doraise, 4)
void __thiscall MSVCP_bad_typeid__Doraise(const bad_typeid *this)
{
    if (_Raise_handler) _Raise_handler(this);
    _CxxThrowException((void*)this, &bad_typeid_exception_type);
}

/* --- __non_rtti_object --- */
typedef bad_typeid non_rtti_object;

DEFINE_THISCALL_WRAPPER(MSVCP_non_rtti_object_ctor, 8)
non_rtti_object* __thiscall MSVCP_non_rtti_object_ctor(non_rtti_object *this, const char *name)
{
    TRACE("(%p %s)\n", this, debugstr_a(name));
    MSVCP_bad_typeid_ctor(this, name);
    this->vtable = &non_rtti_object_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(non_rtti_object_copy_ctor, 8)
non_rtti_object* __thiscall non_rtti_object_copy_ctor(non_rtti_object *this, const non_rtti_object *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    bad_typeid_copy_ctor(this, rhs);
    this->vtable = &non_rtti_object_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_non_rtti_object_dtor, 4)
void __thiscall MSVCP_non_rtti_object_dtor(non_rtti_object *this)
{
    TRACE("(%p)\n", this);
    MSVCP_bad_typeid_dtor(this);
}

DEFINE_THISCALL_WRAPPER(MSVCP_non_rtti_object_vector_dtor, 8)
void* __thiscall MSVCP_non_rtti_object_vector_dtor(non_rtti_object *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            MSVCP_non_rtti_object_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        MSVCP_non_rtti_object_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_non_rtti_object_assign, 8)
non_rtti_object* __thiscall MSVCP_non_rtti_object_assign(non_rtti_object *this, const non_rtti_object *rhs)
{
    if (this != rhs)
    {
        MSVCP_non_rtti_object_dtor(this);
        non_rtti_object_copy_ctor(this, rhs);
    }
    return this;
}

DEFINE_RTTI_DATA(non_rtti_object, 0, ".?AV__non_rtti_object@std@@", bad_typeid_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(non_rtti_object, MSVCP_non_rtti_object_dtor, bad_typeid_cxx_type_info, extra_exception_cxx_type_info)

/* --- domain_error --- */
typedef logic_error domain_error;

DEFINE_THISCALL_WRAPPER(domain_error_copy_ctor, 8)
domain_error* __thiscall domain_error_copy_ctor(domain_error *this, const domain_error *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    logic_error_copy_ctor(this, rhs);
    this->e.vtable = &domain_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_domain_error_ctor_bstr, 8)
domain_error* __thiscall MSVCP_domain_error_ctor_bstr(domain_error *this, const basic_string_char *str)
{
    const char *name = MSVCP_basic_string_char_c_str(str);
    TRACE("(%p %s)\n", this, debugstr_a(name));
    MSVCP_logic_error_ctor(this, name);
    this->e.vtable = &domain_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_domain_error_assign, 8)
domain_error* __thiscall MSVCP_domain_error_assign(domain_error *this, const domain_error *rhs)
{
    if (this != rhs)
    {
        MSVCP_logic_error_dtor(this);
        domain_error_copy_ctor(this, rhs);
    }
    return this;
}

DEFINE_RTTI_DATA(domain_error, 0, ".?AVdomain_error@std@@", extra_logic_error_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(domain_error, MSVCP_logic_error_dtor, extra_logic_error_cxx_type_info, extra_exception_cxx_type_info)

DEFINE_THISCALL_WRAPPER(MSVCP_domain_error__Doraise, 4)
void __thiscall MSVCP_domain_error__Doraise(const domain_error *this)
{
    if (_Raise_handler) _Raise_handler(&this->e);
    _CxxThrowException((void*)this, &domain_error_exception_type);
}

/* --- overflow_error --- */
typedef runtime_error overflow_error;

DEFINE_THISCALL_WRAPPER(overflow_error_copy_ctor, 8)
overflow_error* __thiscall overflow_error_copy_ctor(overflow_error *this, const overflow_error *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    runtime_error_copy_ctor(this, rhs);
    this->e.vtable = &overflow_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_overflow_error_ctor_bstr, 8)
overflow_error* __thiscall MSVCP_overflow_error_ctor_bstr(overflow_error *this, const basic_string_char *str)
{
    TRACE("(%p %p)\n", this, str);
    MSVCP_runtime_error_ctor_bstr(this, str);
    this->e.vtable = &overflow_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_overflow_error_assign, 8)
overflow_error* __thiscall MSVCP_overflow_error_assign(overflow_error *this, const overflow_error *rhs)
{
    if (this != rhs)
    {
        MSVCP_runtime_error_dtor(this);
        overflow_error_copy_ctor(this, rhs);
    }
    return this;
}

DEFINE_RTTI_DATA(overflow_error, 0, ".?AVoverflow_error@std@@", extra_runtime_error_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(overflow_error, MSVCP_runtime_error_dtor, extra_runtime_error_cxx_type_info, extra_exception_cxx_type_info)

DEFINE_THISCALL_WRAPPER(MSVCP_overflow_error__Doraise, 4)
void __thiscall MSVCP_overflow_error__Doraise(const overflow_error *this)
{
    if (_Raise_handler) _Raise_handler(&this->e);
    _CxxThrowException((void*)this, &overflow_error_exception_type);
}

/* --- underflow_error --- */
typedef runtime_error underflow_error;

DEFINE_THISCALL_WRAPPER(underflow_error_copy_ctor, 8)
underflow_error* __thiscall underflow_error_copy_ctor(underflow_error *this, const underflow_error *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    runtime_error_copy_ctor(this, rhs);
    this->e.vtable = &underflow_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_underflow_error_ctor_bstr, 8)
underflow_error* __thiscall MSVCP_underflow_error_ctor_bstr(underflow_error *this, const basic_string_char *str)
{
    TRACE("(%p %p)\n", this, str);
    MSVCP_runtime_error_ctor_bstr(this, str);
    this->e.vtable = &underflow_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(MSVCP_underflow_error_assign, 8)
underflow_error* __thiscall MSVCP_underflow_error_assign(underflow_error *this, const underflow_error *rhs)
{
    if (this != rhs)
    {
        MSVCP_runtime_error_dtor(this);
        underflow_error_copy_ctor(this, rhs);
    }
    return this;
}

DEFINE_RTTI_DATA(underflow_error, 0, ".?AVunderflow_error@std@@", extra_runtime_error_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(underflow_error, MSVCP_runtime_error_dtor, extra_runtime_error_cxx_type_info, extra_exception_cxx_type_info)

DEFINE_THISCALL_WRAPPER(MSVCP_underflow_error__Doraise, 4)
void __thiscall MSVCP_underflow_error__Doraise(const underflow_error *this)
{
    if (_Raise_handler) _Raise_handler(&this->e);
    _CxxThrowException((void*)this, &underflow_error_exception_type);
}

/* =========================================================================
 * 4. char_traits / locale::id / locale / _Locinfo / ctype / codecvt / numpunct
 * ========================================================================= */

char* __cdecl MSVCP_char_traits_char_assignn_ref(char *str, size_t count, const char *ch)
{
    if (count)
        memset(str, (unsigned char)*ch, count);
    return str;
}

wchar_t* __cdecl MSVCP_char_traits_wchar_assignn_ref(wchar_t *str, size_t count, const wchar_t *ch)
{
    size_t i;
    wchar_t c = *ch;
    for (i = 0; i < count; i++)
        str[i] = c;
    return str;
}

DEFINE_THISCALL_WRAPPER(locale_id_assign, 8)
locale_id* __thiscall locale_id_assign(locale_id *this, const locale_id *rhs)
{
    this->id = rhs->id;
    return this;
}

DEFINE_THISCALL_WRAPPER(locale_operator_call_bstr, 12)
bool __thiscall locale_operator_call_bstr(const locale *this,
        const basic_string_char *lhs, const basic_string_char *rhs)
{
    const collate *col = (const collate*)locale__Getfacet(this, locale_id_operator_size_t(&collate_char_id));
    const char *s1 = MSVCP_basic_string_char_c_str(lhs);
    size_t l1 = MSVCP_basic_string_char_length(lhs);
    const char *s2 = MSVCP_basic_string_char_c_str(rhs);
    size_t l2 = MSVCP_basic_string_char_length(rhs);
    if (col)
        return collate_char_compare(col, s1, s1 + l1, s2, s2 + l2) < 0;
    else
    {
        size_t minlen = l1 < l2 ? l1 : l2;
        int cmp = minlen ? memcmp(s1, s2, minlen) : 0;
        return cmp < 0 || (cmp == 0 && l1 < l2);
    }
}

DEFINE_THISCALL_WRAPPER(_Locinfo_copy_ctor, 8)
_Locinfo* __thiscall _Locinfo_copy_ctor(_Locinfo *this, const _Locinfo *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    _Lockit_ctor_locktype(&this->lock, _LOCK_LOCALE);
    MSVCP_basic_string_char_copy_ctor(&this->days, &rhs->days);
    MSVCP_basic_string_char_copy_ctor(&this->months, &rhs->months);
    MSVCP_basic_string_char_copy_ctor(&this->oldlocname, &rhs->oldlocname);
    MSVCP_basic_string_char_copy_ctor(&this->newlocname, &rhs->newlocname);
    return this;
}

DEFINE_THISCALL_WRAPPER(_Locinfo_assign, 8)
_Locinfo* __thiscall _Locinfo_assign(_Locinfo *this, const _Locinfo *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
    {
        MSVCP_basic_string_char_assign(&this->days, &rhs->days);
        MSVCP_basic_string_char_assign(&this->months, &rhs->months);
        MSVCP_basic_string_char_assign(&this->oldlocname, &rhs->oldlocname);
        MSVCP_basic_string_char_assign(&this->newlocname, &rhs->newlocname);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(_Locinfo__Getno, 4)
const char* __thiscall _Locinfo__Getno(const _Locinfo *this)
{
    return "no";
}

DEFINE_THISCALL_WRAPPER(_Locinfo__Getyes, 4)
const char* __thiscall _Locinfo__Getyes(const _Locinfo *this)
{
    return "yes";
}

void __cdecl ctype_char__Term(void)
{
    TRACE("()\n");
    if (ctype_char__Cltab)
    {
        free((void*)ctype_char__Cltab);
        ctype_char__Cltab = NULL;
    }
}

void __cdecl locale__Tidy(void)
{
    TRACE("()\n");
}

DEFINE_THISCALL_WRAPPER(numpunct_char_ctor_locinfo_vc6, 12)
numpunct_char* __thiscall numpunct_char_ctor_locinfo_vc6(numpunct_char *this,
        const _Locinfo *locinfo, size_t refs)
{
    return numpunct_char_ctor_locinfo(this, locinfo, refs, FALSE);
}

DEFINE_THISCALL_WRAPPER(numpunct_short_ctor_locinfo_vc6, 12)
numpunct_wchar* __thiscall numpunct_short_ctor_locinfo_vc6(numpunct_wchar *this,
        const _Locinfo *locinfo, size_t refs)
{
    return numpunct_short_ctor_locinfo(this, locinfo, refs, FALSE);
}

DEFINE_THISCALL_WRAPPER(numpunct_char__Init_vc6, 8)
void __thiscall numpunct_char__Init_vc6(numpunct_char *this, const _Locinfo *locinfo)
{
    numpunct_char__Init(this, locinfo, FALSE);
}

DEFINE_THISCALL_WRAPPER(numpunct_short__Init_vc6, 8)
void __thiscall numpunct_short__Init_vc6(numpunct_wchar *this, const _Locinfo *locinfo)
{
    numpunct_wchar__Init(this, locinfo, FALSE);
}

DEFINE_THISCALL_WRAPPER(codecvt_short_do_length_vc6, 20)
int __thiscall codecvt_short_do_length_vc6(const codecvt_wchar *this, int *state,
        const wchar_t *from, const wchar_t *from_end, size_t max)
{
    size_t count = (from && from_end && from_end > from) ? (size_t)(from_end - from) : 0;
    if (count > max)
        count = max;
    return (int)count;
}

DEFINE_THISCALL_WRAPPER(codecvt_short_length_vc6, 20)
int __thiscall codecvt_short_length_vc6(const codecvt_wchar *this, int *state,
        const wchar_t *from, const wchar_t *from_end, size_t max)
{
    return codecvt_short_do_length_vc6(this, state, from, from_end, max);
}

/* --- VC6 0-arg _Getcat(void) functions --- */
size_t __cdecl msvcp60_getcat_collate(void)  { return 1; }
size_t __cdecl msvcp60_getcat_ctype(void)    { return 2; }
size_t __cdecl msvcp60_getcat_monetary(void) { return 3; }
size_t __cdecl msvcp60_getcat_numeric(void)  { return 4; }
size_t __cdecl msvcp60_getcat_time(void)     { return 5; }
size_t __cdecl msvcp60_getcat_messages(void) { return 6; }
size_t __cdecl msvcp60_getcat_facet(void)    { return (size_t)-1; }

/* =========================================================================
 * 5. VC6 Static num_get / num_put / time_get Helpers
 * ========================================================================= */

static inline void put_char_iter(ostreambuf_iterator_char *iter, char c)
{
    if (!iter->strbuf || basic_streambuf_char_sputc(iter->strbuf, c) == EOF)
        iter->failed = TRUE;
}

static inline void put_wchar_iter(ostreambuf_iterator_wchar *iter, wchar_t c)
{
    if (!iter->strbuf || basic_streambuf_wchar_sputc(iter->strbuf, c) == WEOF)
        iter->failed = TRUE;
}

int __cdecl num_get_char__Getffld_vc6(char *dest, istreambuf_iterator_char *first,
        istreambuf_iterator_char *last, const locale *loc)
{
    num_get ng;
    memset(&ng, 0, sizeof(ng));
    return num_get_char__Getffld(&ng, dest, first, last, loc);
}

int __cdecl num_get_short__Getffld_vc6(char *dest, istreambuf_iterator_wchar *first,
        istreambuf_iterator_wchar *last, const locale *loc)
{
    num_get ng;
    memset(&ng, 0, sizeof(ng));
    return num_get_short__Getffld(&ng, dest, first, last, loc);
}

int __cdecl num_get_char__Getifld_vc6(char *dest, istreambuf_iterator_char *first,
        istreambuf_iterator_char *last, int basefield, const locale *loc)
{
    num_get ng;
    memset(&ng, 0, sizeof(ng));
    return num_get_char__Getifld(&ng, dest, first, last, basefield, loc);
}

int __cdecl num_get_short__Getifld_vc6(char *dest, istreambuf_iterator_wchar *first,
        istreambuf_iterator_wchar *last, int basefield, const locale *loc)
{
    num_get ng;
    memset(&ng, 0, sizeof(ng));
    return num_get_short__Getifld(&ng, dest, first, last, basefield, loc);
}

int __cdecl time_get_char__Getint_vc6(istreambuf_iterator_char *first,
        istreambuf_iterator_char *last, int lo, int hi, int *val)
{
    time_get_char tg;
    memset(&tg, 0, sizeof(tg));
    return time_get_char__Getint(&tg, first, last, lo, hi, val);
}

int __cdecl time_get_short__Getint_vc6(istreambuf_iterator_wchar *first,
        istreambuf_iterator_wchar *last, int lo, int hi, int *val)
{
    time_get_wchar tg;
    memset(&tg, 0, sizeof(tg));
    return time_get_wchar__Getint(&tg, first, last, lo, hi, val);
}

char* __cdecl num_put_char__Ffmt_vc6(char *fmt, char spec, int fmtfl)
{
    return num_put_char__Ffmt(NULL, fmt, spec, fmtfl);
}

char* __cdecl num_put_short__Ffmt_vc6(char *fmt, char spec, int fmtfl)
{
    return num_put_wchar__Ffmt(NULL, fmt, spec, fmtfl);
}

char* __cdecl num_put_char__Ifmt_cstr_vc6(char *fmt, const char *spec, int fmtfl)
{
    return num_put_char__Ifmt(NULL, fmt, spec, fmtfl);
}

char* __cdecl num_put_short__Ifmt_cstr_vc6(char *fmt, const char *spec, int fmtfl)
{
    return num_put_wchar__Ifmt(NULL, fmt, spec, fmtfl);
}

char* __cdecl num_put_char__Ifmt_ch_vc6(char *fmt, char spec, int fmtfl)
{
    char spec_buf[3];
    spec_buf[0] = 'l';
    spec_buf[1] = spec;
    spec_buf[2] = '\0';
    return num_put_char__Ifmt(NULL, fmt, spec_buf, fmtfl);
}

char* __cdecl num_put_short__Ifmt_ch_vc6(char *fmt, char spec, int fmtfl)
{
    char spec_buf[3];
    spec_buf[0] = 'l';
    spec_buf[1] = spec;
    spec_buf[2] = '\0';
    return num_put_wchar__Ifmt(NULL, fmt, spec_buf, fmtfl);
}

ostreambuf_iterator_char* __cdecl num_put_char__Fput_vc6(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, ios_base *base, char fill,
        const char *buf, size_t beforepoint, size_t count)
{
    const numpunct_char *np;
    char dec_src = *localeconv()->decimal_point;
    char dec_dst = '.';
    size_t i, prefix = 0, pad = 0;
    int adjust = base->fmtfl & FMTFLAG_adjustfield;

    np = (const numpunct_char*)locale__Getfacet(IOS_LOCALE(base),
            locale_id_operator_size_t(&numpunct_char_id));
    if (np)
        dec_dst = numpunct_char_decimal_point(np);

    if (count > 0 && (buf[0] == '+' || buf[0] == '-'))
        prefix = 1;

    if (base->wide > 0 && (size_t)base->wide > count)
        pad = (size_t)base->wide - count;
    base->wide = 0;

    if (adjust != FMTFLAG_left && adjust != FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_char_iter(&dest, fill);

    for (i = 0; i < prefix; i++)
        put_char_iter(&dest, buf[i]);

    if (adjust == FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_char_iter(&dest, fill);

    for (i = prefix; i < count; i++)
        put_char_iter(&dest, buf[i] == dec_src ? dec_dst : buf[i]);

    if (adjust == FMTFLAG_left)
        for (i = 0; i < pad; i++) put_char_iter(&dest, fill);

    *ret = dest;
    return ret;
}

ostreambuf_iterator_wchar* __cdecl num_put_short__Fput_vc6(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, ios_base *base, wchar_t fill,
        const char *buf, size_t beforepoint, size_t count)
{
    const numpunct_wchar *np;
    const ctype_wchar *ct = ctype_short_use_facet(IOS_LOCALE(base));
    char dec_src = *localeconv()->decimal_point;
    wchar_t dec_dst = '.';
    size_t i, prefix = 0, pad = 0;
    int adjust = base->fmtfl & FMTFLAG_adjustfield;

    np = (const numpunct_wchar*)locale__Getfacet(IOS_LOCALE(base),
            locale_id_operator_size_t(&numpunct_short_id));
    if (np)
        dec_dst = numpunct_wchar_decimal_point(np);

    if (count > 0 && (buf[0] == '+' || buf[0] == '-'))
        prefix = 1;

    if (base->wide > 0 && (size_t)base->wide > count)
        pad = (size_t)base->wide - count;
    base->wide = 0;

    if (adjust != FMTFLAG_left && adjust != FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_wchar_iter(&dest, fill);

    for (i = 0; i < prefix; i++)
        put_wchar_iter(&dest, ctype_wchar_widen_ch(ct, buf[i]));

    if (adjust == FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_wchar_iter(&dest, fill);

    for (i = prefix; i < count; i++)
        put_wchar_iter(&dest, buf[i] == dec_src ? dec_dst : ctype_wchar_widen_ch(ct, buf[i]));

    if (adjust == FMTFLAG_left)
        for (i = 0; i < pad; i++) put_wchar_iter(&dest, fill);

    *ret = dest;
    return ret;
}

ostreambuf_iterator_char* __cdecl num_put_char__Iput_vc6(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, ios_base *base, char fill, char *buf, size_t count)
{
    num_put np;
    memset(&np, 0, sizeof(np));
    return num_put_char__Iput(&np, ret, dest, base, fill, buf, count);
}

ostreambuf_iterator_wchar* __cdecl num_put_short__Iput_vc6(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, ios_base *base, wchar_t fill, char *buf, size_t count)
{
    num_put np;
    memset(&np, 0, sizeof(np));
    return num_put_short__Iput(&np, ret, dest, base, fill, buf, count);
}

ostreambuf_iterator_char* __cdecl num_put_char__Put_vc6(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, const char *ptr, size_t count)
{
    return num_put_char__Put(NULL, ret, dest, ptr, count);
}

ostreambuf_iterator_wchar* __cdecl num_put_short__Put_vc6(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, const wchar_t *ptr, size_t count)
{
    return num_put_wchar__Put(NULL, ret, dest, ptr, count);
}

ostreambuf_iterator_char* __cdecl num_put_char__Putc_vc6(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, const char *ptr, size_t count)
{
    return num_put_char__Putc(NULL, ret, dest, ptr, count);
}

ostreambuf_iterator_wchar* __cdecl num_put_short__Putc_vc6(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, const char *ptr, size_t count)
{
    num_put np;
    memset(&np, 0, sizeof(np));
    return num_put_wchar__Putc(&np, ret, dest, ptr, count);
}

ostreambuf_iterator_char* __cdecl num_put_char__Rep_vc6(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, char c, size_t count)
{
    return num_put_char__Rep(NULL, ret, dest, c, count);
}

ostreambuf_iterator_wchar* __cdecl num_put_short__Rep_vc6(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, wchar_t c, size_t count)
{
    return num_put_wchar__Rep(NULL, ret, dest, c, count);
}

/* =========================================================================
 * 6. time_base / money_base / messages_base Facet Bases
 * ========================================================================= */

extern const vtable_ptr extra_time_base_vtable;
extern const vtable_ptr money_base_vtable;
extern const vtable_ptr messages_base_vtable;

typedef struct {
    locale_facet facet;
} extra_time_base;

DEFINE_THISCALL_WRAPPER(extra_time_base_ctor_refs, 8)
extra_time_base* __thiscall extra_time_base_ctor_refs(extra_time_base *this, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &extra_time_base_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(extra_time_base_ctor_default, 4)
void __thiscall extra_time_base_ctor_default(extra_time_base *this)
{
    extra_time_base_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(extra_time_base_dtor, 4)
void __thiscall extra_time_base_dtor(extra_time_base *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_RTTI_DATA(extra_time_base, 0, ".?AVtime_base@std@@", extra_locale_facet_rtti_base_descriptor)

typedef struct {
    char field[4];
} money_base_pattern;

typedef struct {
    locale_facet facet;
} money_base;

enum {
    MONEY_PART_none   = 0,
    MONEY_PART_sign   = 1,
    MONEY_PART_space  = 2,
    MONEY_PART_symbol = 3,
    MONEY_PART_value  = 4
};

DEFINE_THISCALL_WRAPPER(money_base_ctor_refs, 8)
money_base* __thiscall money_base_ctor_refs(money_base *this, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_base_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(money_base_ctor_default, 4)
void __thiscall money_base_ctor_default(money_base *this)
{
    money_base_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(money_base_dtor, 4)
void __thiscall money_base_dtor(money_base *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_RTTI_DATA(money_base, 0, ".?AVmoney_base@std@@", extra_locale_facet_rtti_base_descriptor)

typedef struct {
    locale_facet facet;
} messages_base;

DEFINE_THISCALL_WRAPPER(messages_base_ctor_refs, 8)
messages_base* __thiscall messages_base_ctor_refs(messages_base *this, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &messages_base_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_base_ctor_default, 4)
void __thiscall messages_base_ctor_default(messages_base *this)
{
    messages_base_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(messages_base_dtor, 4)
void __thiscall messages_base_dtor(messages_base *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_RTTI_DATA(messages_base, 0, ".?AVmessages_base@std@@", extra_locale_facet_rtti_base_descriptor)

/* =========================================================================
 * 7. _Mpunct<char>, _Mpunct<unsigned short>, moneypunct<T, Intl>
 * ========================================================================= */

extern const vtable_ptr mpunct_char_vtable;
extern const vtable_ptr mpunct_short_vtable;
extern const vtable_ptr moneypunct_char_true_vtable;
extern const vtable_ptr moneypunct_char_false_vtable;
extern const vtable_ptr moneypunct_short_true_vtable;
extern const vtable_ptr moneypunct_short_false_vtable;

locale_id moneypunct_char_true_id  = {0};
locale_id moneypunct_char_false_id = {0};
locale_id moneypunct_short_true_id  = {0};
locale_id moneypunct_short_false_id = {0};

typedef struct {
    money_base base;
    char *grouping;
    char dp;
    char sep;
    char *curr_symbol;
    char *positive_sign;
    char *negative_sign;
    int frac_digits;
    money_base_pattern pos_format;
    money_base_pattern neg_format;
    bool intl;
} mpunct_char;

typedef struct {
    money_base base;
    char *grouping;
    wchar_t dp;
    wchar_t sep;
    wchar_t *curr_symbol;
    wchar_t *positive_sign;
    wchar_t *negative_sign;
    int frac_digits;
    money_base_pattern pos_format;
    money_base_pattern neg_format;
    bool intl;
} mpunct_short;

static char *dup_cstr(const char *s)
{
    size_t len = s ? strlen(s) : 0;
    char *p = operator_new(len + 1);
    if (len) memcpy(p, s, len);
    p[len] = '\0';
    return p;
}

static wchar_t *dup_widen_cstr(const char *s)
{
    size_t i, len = s ? strlen(s) : 0;
    wchar_t *p = operator_new((len + 1) * sizeof(wchar_t));
    for (i = 0; i < len; i++)
        p[i] = (unsigned char)s[i];
    p[len] = 0;
    return p;
}

static void mpunct_make_pattern(money_base_pattern *pat, char sign_posn, char cs_precedes, char sep_by_space)
{
    char sep = (sep_by_space == 1) ? MONEY_PART_space : MONEY_PART_none;
    char *f = pat->field;

    if (cs_precedes == 1)
    {
        switch (sign_posn)
        {
        case 0:
        case 1:
            f[0] = MONEY_PART_sign;   f[1] = MONEY_PART_symbol; f[2] = sep;              f[3] = MONEY_PART_value;
            break;
        case 2:
            f[0] = MONEY_PART_symbol; f[1] = sep;               f[2] = MONEY_PART_value; f[3] = MONEY_PART_sign;
            break;
        case 3:
            f[0] = MONEY_PART_sign;   f[1] = MONEY_PART_symbol; f[2] = sep;              f[3] = MONEY_PART_value;
            break;
        case 4:
            f[0] = MONEY_PART_symbol; f[1] = MONEY_PART_sign;   f[2] = sep;              f[3] = MONEY_PART_value;
            break;
        default:
            f[0] = MONEY_PART_symbol; f[1] = MONEY_PART_sign;   f[2] = MONEY_PART_none;  f[3] = MONEY_PART_value;
            break;
        }
    }
    else if (cs_precedes == 0)
    {
        switch (sign_posn)
        {
        case 0:
        case 1:
            f[0] = MONEY_PART_sign;  f[1] = MONEY_PART_value; f[2] = sep;               f[3] = MONEY_PART_symbol;
            break;
        case 2:
            f[0] = MONEY_PART_value; f[1] = sep;              f[2] = MONEY_PART_symbol; f[3] = MONEY_PART_sign;
            break;
        case 3:
            f[0] = MONEY_PART_value; f[1] = MONEY_PART_sign;  f[2] = sep;               f[3] = MONEY_PART_symbol;
            break;
        case 4:
            f[0] = MONEY_PART_value; f[1] = sep;              f[2] = MONEY_PART_symbol; f[3] = MONEY_PART_sign;
            break;
        default:
            f[0] = MONEY_PART_symbol; f[1] = MONEY_PART_sign; f[2] = MONEY_PART_none;   f[3] = MONEY_PART_value;
            break;
        }
    }
    else
    {
        f[0] = MONEY_PART_symbol;
        f[1] = MONEY_PART_sign;
        f[2] = MONEY_PART_none;
        f[3] = MONEY_PART_value;
    }
}

/* --- _Mpunct<char> --- */

DEFINE_THISCALL_WRAPPER(mpunct_char__Makpat, 20)
void __thiscall mpunct_char__Makpat(mpunct_char *this, money_base_pattern *pat,
        char sign_posn, char cs_precedes, char sep_by_space)
{
    mpunct_make_pattern(pat, sign_posn, cs_precedes, sep_by_space);
}

DEFINE_THISCALL_WRAPPER(mpunct_char__Init, 8)
void __thiscall mpunct_char__Init(mpunct_char *this, const _Locinfo *locinfo)
{
    const struct lconv *lc = _Locinfo__Getlconv(locinfo);
    const char *cs = this->intl ? lc->int_curr_symbol : lc->currency_symbol;
    int fd = this->intl ? lc->int_frac_digits : lc->frac_digits;

    this->grouping = dup_cstr(lc->mon_grouping);
    this->dp = (lc->mon_decimal_point && lc->mon_decimal_point[0]) ? lc->mon_decimal_point[0] : '\0';
    this->sep = (lc->mon_thousands_sep && lc->mon_thousands_sep[0]) ? lc->mon_thousands_sep[0] : '\0';
    this->curr_symbol = dup_cstr(cs);
    this->positive_sign = dup_cstr(lc->positive_sign);
    this->negative_sign = dup_cstr(lc->negative_sign);
    this->frac_digits = (fd == CHAR_MAX) ? 0 : fd;

    if (this->intl)
    {
        mpunct_make_pattern(&this->pos_format, lc->p_sign_posn, lc->p_cs_precedes, lc->p_sep_by_space);
        mpunct_make_pattern(&this->neg_format, lc->n_sign_posn, lc->n_cs_precedes, lc->n_sep_by_space);
    }
    else
    {
        mpunct_make_pattern(&this->pos_format, lc->p_sign_posn, lc->p_cs_precedes, lc->p_sep_by_space);
        mpunct_make_pattern(&this->neg_format, lc->n_sign_posn, lc->n_cs_precedes, lc->n_sep_by_space);
    }
}

DEFINE_THISCALL_WRAPPER(mpunct_char_ctor_locinfo, 16)
mpunct_char* __thiscall mpunct_char_ctor_locinfo(mpunct_char *this,
        const _Locinfo *locinfo, size_t refs, bool intl)
{
    money_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &mpunct_char_vtable;
    this->intl = intl;
    mpunct_char__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_ctor_refs, 12)
mpunct_char* __thiscall mpunct_char_ctor_refs(mpunct_char *this, size_t refs, bool intl)
{
    _Locinfo locinfo;
    money_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &mpunct_char_vtable;
    this->intl = intl;
    _Locinfo_ctor(&locinfo);
    mpunct_char__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_dtor, 4)
void __thiscall mpunct_char_dtor(mpunct_char *this)
{
    operator_delete(this->grouping);
    operator_delete(this->curr_symbol);
    operator_delete(this->positive_sign);
    operator_delete(this->negative_sign);
    money_base_dtor(&this->base);
}

DEFINE_THISCALL_WRAPPER(mpunct_char_vector_dtor, 8)
void* __thiscall mpunct_char_vector_dtor(mpunct_char *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            mpunct_char_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        mpunct_char_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_decimal_point, 4)
char __thiscall mpunct_char_do_decimal_point(const mpunct_char *this)
{
    return this->dp;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_thousands_sep, 4)
char __thiscall mpunct_char_do_thousands_sep(const mpunct_char *this)
{
    return this->sep;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_grouping, 8)
basic_string_char* __thiscall mpunct_char_do_grouping(const mpunct_char *this, basic_string_char *ret)
{
    return MSVCP_basic_string_char_ctor_cstr(ret, this->grouping ? this->grouping : "");
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_curr_symbol, 8)
basic_string_char* __thiscall mpunct_char_do_curr_symbol(const mpunct_char *this, basic_string_char *ret)
{
    return MSVCP_basic_string_char_ctor_cstr(ret, this->curr_symbol ? this->curr_symbol : "");
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_positive_sign, 8)
basic_string_char* __thiscall mpunct_char_do_positive_sign(const mpunct_char *this, basic_string_char *ret)
{
    return MSVCP_basic_string_char_ctor_cstr(ret, this->positive_sign ? this->positive_sign : "");
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_negative_sign, 8)
basic_string_char* __thiscall mpunct_char_do_negative_sign(const mpunct_char *this, basic_string_char *ret)
{
    return MSVCP_basic_string_char_ctor_cstr(ret, this->negative_sign ? this->negative_sign : "");
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_frac_digits, 4)
int __thiscall mpunct_char_do_frac_digits(const mpunct_char *this)
{
    return this->frac_digits;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_pos_format, 8)
money_base_pattern* __thiscall mpunct_char_do_pos_format(const mpunct_char *this, money_base_pattern *ret)
{
    *ret = this->pos_format;
    return ret;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_do_neg_format, 8)
money_base_pattern* __thiscall mpunct_char_do_neg_format(const mpunct_char *this, money_base_pattern *ret)
{
    *ret = this->neg_format;
    return ret;
}

DEFINE_THISCALL_WRAPPER(mpunct_char_decimal_point, 4)
char __thiscall mpunct_char_decimal_point(const mpunct_char *this)
{
    return CALL_VTBL_FUNC(this, 4, char, (const mpunct_char*), (this));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_thousands_sep, 4)
char __thiscall mpunct_char_thousands_sep(const mpunct_char *this)
{
    return CALL_VTBL_FUNC(this, 8, char, (const mpunct_char*), (this));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_grouping, 8)
basic_string_char* __thiscall mpunct_char_grouping(const mpunct_char *this, basic_string_char *ret)
{
    return CALL_VTBL_FUNC(this, 12, basic_string_char*, (const mpunct_char*, basic_string_char*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_curr_symbol, 8)
basic_string_char* __thiscall mpunct_char_curr_symbol(const mpunct_char *this, basic_string_char *ret)
{
    return CALL_VTBL_FUNC(this, 16, basic_string_char*, (const mpunct_char*, basic_string_char*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_positive_sign, 8)
basic_string_char* __thiscall mpunct_char_positive_sign(const mpunct_char *this, basic_string_char *ret)
{
    return CALL_VTBL_FUNC(this, 20, basic_string_char*, (const mpunct_char*, basic_string_char*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_negative_sign, 8)
basic_string_char* __thiscall mpunct_char_negative_sign(const mpunct_char *this, basic_string_char *ret)
{
    return CALL_VTBL_FUNC(this, 24, basic_string_char*, (const mpunct_char*, basic_string_char*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_frac_digits, 4)
int __thiscall mpunct_char_frac_digits(const mpunct_char *this)
{
    return CALL_VTBL_FUNC(this, 28, int, (const mpunct_char*), (this));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_pos_format, 8)
money_base_pattern* __thiscall mpunct_char_pos_format(const mpunct_char *this, money_base_pattern *ret)
{
    return CALL_VTBL_FUNC(this, 32, money_base_pattern*, (const mpunct_char*, money_base_pattern*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_char_neg_format, 8)
money_base_pattern* __thiscall mpunct_char_neg_format(const mpunct_char *this, money_base_pattern *ret)
{
    return CALL_VTBL_FUNC(this, 36, money_base_pattern*, (const mpunct_char*, money_base_pattern*), (this, ret));
}

DEFINE_RTTI_DATA(mpunct_char, 0, ".?AV?$_Mpunct@D@std@@", money_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)

/* --- _Mpunct<unsigned short> --- */

DEFINE_THISCALL_WRAPPER(mpunct_short__Makpat, 20)
void __thiscall mpunct_short__Makpat(mpunct_short *this, money_base_pattern *pat,
        char sign_posn, char cs_precedes, char sep_by_space)
{
    mpunct_make_pattern(pat, sign_posn, cs_precedes, sep_by_space);
}

DEFINE_THISCALL_WRAPPER(mpunct_short__Init, 8)
void __thiscall mpunct_short__Init(mpunct_short *this, const _Locinfo *locinfo)
{
    const struct lconv *lc = _Locinfo__Getlconv(locinfo);
    const char *cs = this->intl ? lc->int_curr_symbol : lc->currency_symbol;
    int fd = this->intl ? lc->int_frac_digits : lc->frac_digits;

    this->grouping = dup_cstr(lc->mon_grouping);
    this->dp = (lc->mon_decimal_point && lc->mon_decimal_point[0]) ? (unsigned char)lc->mon_decimal_point[0] : 0;
    this->sep = (lc->mon_thousands_sep && lc->mon_thousands_sep[0]) ? (unsigned char)lc->mon_thousands_sep[0] : 0;
    this->curr_symbol = dup_widen_cstr(cs);
    this->positive_sign = dup_widen_cstr(lc->positive_sign);
    this->negative_sign = dup_widen_cstr(lc->negative_sign);
    this->frac_digits = (fd == CHAR_MAX) ? 0 : fd;
    mpunct_make_pattern(&this->pos_format, lc->p_sign_posn, lc->p_cs_precedes, lc->p_sep_by_space);
    mpunct_make_pattern(&this->neg_format, lc->n_sign_posn, lc->n_cs_precedes, lc->n_sep_by_space);
}

DEFINE_THISCALL_WRAPPER(mpunct_short_ctor_locinfo, 16)
mpunct_short* __thiscall mpunct_short_ctor_locinfo(mpunct_short *this,
        const _Locinfo *locinfo, size_t refs, bool intl)
{
    money_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &mpunct_short_vtable;
    this->intl = intl;
    mpunct_short__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_ctor_refs, 12)
mpunct_short* __thiscall mpunct_short_ctor_refs(mpunct_short *this, size_t refs, bool intl)
{
    _Locinfo locinfo;
    money_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &mpunct_short_vtable;
    this->intl = intl;
    _Locinfo_ctor(&locinfo);
    mpunct_short__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_dtor, 4)
void __thiscall mpunct_short_dtor(mpunct_short *this)
{
    operator_delete(this->grouping);
    operator_delete(this->curr_symbol);
    operator_delete(this->positive_sign);
    operator_delete(this->negative_sign);
    money_base_dtor(&this->base);
}

DEFINE_THISCALL_WRAPPER(mpunct_short_vector_dtor, 8)
void* __thiscall mpunct_short_vector_dtor(mpunct_short *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            mpunct_short_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        mpunct_short_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_decimal_point, 4)
wchar_t __thiscall mpunct_short_do_decimal_point(const mpunct_short *this)
{
    return this->dp;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_thousands_sep, 4)
wchar_t __thiscall mpunct_short_do_thousands_sep(const mpunct_short *this)
{
    return this->sep;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_grouping, 8)
basic_string_char* __thiscall mpunct_short_do_grouping(const mpunct_short *this, basic_string_char *ret)
{
    return MSVCP_basic_string_char_ctor_cstr(ret, this->grouping ? this->grouping : "");
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_curr_symbol, 8)
basic_string_wchar* __thiscall mpunct_short_do_curr_symbol(const mpunct_short *this, basic_string_wchar *ret)
{
    static const wchar_t empty[] = {0};
    return MSVCP_basic_string_wchar_ctor_cstr(ret, this->curr_symbol ? this->curr_symbol : empty);
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_positive_sign, 8)
basic_string_wchar* __thiscall mpunct_short_do_positive_sign(const mpunct_short *this, basic_string_wchar *ret)
{
    static const wchar_t empty[] = {0};
    return MSVCP_basic_string_wchar_ctor_cstr(ret, this->positive_sign ? this->positive_sign : empty);
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_negative_sign, 8)
basic_string_wchar* __thiscall mpunct_short_do_negative_sign(const mpunct_short *this, basic_string_wchar *ret)
{
    static const wchar_t empty[] = {0};
    return MSVCP_basic_string_wchar_ctor_cstr(ret, this->negative_sign ? this->negative_sign : empty);
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_frac_digits, 4)
int __thiscall mpunct_short_do_frac_digits(const mpunct_short *this)
{
    return this->frac_digits;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_pos_format, 8)
money_base_pattern* __thiscall mpunct_short_do_pos_format(const mpunct_short *this, money_base_pattern *ret)
{
    *ret = this->pos_format;
    return ret;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_do_neg_format, 8)
money_base_pattern* __thiscall mpunct_short_do_neg_format(const mpunct_short *this, money_base_pattern *ret)
{
    *ret = this->neg_format;
    return ret;
}

DEFINE_THISCALL_WRAPPER(mpunct_short_decimal_point, 4)
wchar_t __thiscall mpunct_short_decimal_point(const mpunct_short *this)
{
    return CALL_VTBL_FUNC(this, 4, wchar_t, (const mpunct_short*), (this));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_thousands_sep, 4)
wchar_t __thiscall mpunct_short_thousands_sep(const mpunct_short *this)
{
    return CALL_VTBL_FUNC(this, 8, wchar_t, (const mpunct_short*), (this));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_grouping, 8)
basic_string_char* __thiscall mpunct_short_grouping(const mpunct_short *this, basic_string_char *ret)
{
    return CALL_VTBL_FUNC(this, 12, basic_string_char*, (const mpunct_short*, basic_string_char*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_curr_symbol, 8)
basic_string_wchar* __thiscall mpunct_short_curr_symbol(const mpunct_short *this, basic_string_wchar *ret)
{
    return CALL_VTBL_FUNC(this, 16, basic_string_wchar*, (const mpunct_short*, basic_string_wchar*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_positive_sign, 8)
basic_string_wchar* __thiscall mpunct_short_positive_sign(const mpunct_short *this, basic_string_wchar *ret)
{
    return CALL_VTBL_FUNC(this, 20, basic_string_wchar*, (const mpunct_short*, basic_string_wchar*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_negative_sign, 8)
basic_string_wchar* __thiscall mpunct_short_negative_sign(const mpunct_short *this, basic_string_wchar *ret)
{
    return CALL_VTBL_FUNC(this, 24, basic_string_wchar*, (const mpunct_short*, basic_string_wchar*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_frac_digits, 4)
int __thiscall mpunct_short_frac_digits(const mpunct_short *this)
{
    return CALL_VTBL_FUNC(this, 28, int, (const mpunct_short*), (this));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_pos_format, 8)
money_base_pattern* __thiscall mpunct_short_pos_format(const mpunct_short *this, money_base_pattern *ret)
{
    return CALL_VTBL_FUNC(this, 32, money_base_pattern*, (const mpunct_short*, money_base_pattern*), (this, ret));
}

DEFINE_THISCALL_WRAPPER(mpunct_short_neg_format, 8)
money_base_pattern* __thiscall mpunct_short_neg_format(const mpunct_short *this, money_base_pattern *ret)
{
    return CALL_VTBL_FUNC(this, 36, money_base_pattern*, (const mpunct_short*, money_base_pattern*), (this, ret));
}

DEFINE_RTTI_DATA(mpunct_short, 0, ".?AV?$_Mpunct@G@std@@", money_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)

/* --- moneypunct<char, true/false> and moneypunct<unsigned short, true/false> --- */

DEFINE_THISCALL_WRAPPER(moneypunct_char_true_ctor_locinfo, 12)
mpunct_char* __thiscall moneypunct_char_true_ctor_locinfo(mpunct_char *this, const _Locinfo *locinfo, size_t refs)
{
    mpunct_char_ctor_locinfo(this, locinfo, refs, TRUE);
    this->base.facet.vtable = &moneypunct_char_true_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_char_true_ctor_refs, 8)
mpunct_char* __thiscall moneypunct_char_true_ctor_refs(mpunct_char *this, size_t refs)
{
    mpunct_char_ctor_refs(this, refs, TRUE);
    this->base.facet.vtable = &moneypunct_char_true_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_char_true_ctor_default, 4)
void __thiscall moneypunct_char_true_ctor_default(mpunct_char *this)
{
    moneypunct_char_true_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(moneypunct_char_false_ctor_locinfo, 12)
mpunct_char* __thiscall moneypunct_char_false_ctor_locinfo(mpunct_char *this, const _Locinfo *locinfo, size_t refs)
{
    mpunct_char_ctor_locinfo(this, locinfo, refs, FALSE);
    this->base.facet.vtable = &moneypunct_char_false_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_char_false_ctor_refs, 8)
mpunct_char* __thiscall moneypunct_char_false_ctor_refs(mpunct_char *this, size_t refs)
{
    mpunct_char_ctor_refs(this, refs, FALSE);
    this->base.facet.vtable = &moneypunct_char_false_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_char_false_ctor_default, 4)
void __thiscall moneypunct_char_false_ctor_default(mpunct_char *this)
{
    moneypunct_char_false_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(moneypunct_short_true_ctor_locinfo, 12)
mpunct_short* __thiscall moneypunct_short_true_ctor_locinfo(mpunct_short *this, const _Locinfo *locinfo, size_t refs)
{
    mpunct_short_ctor_locinfo(this, locinfo, refs, TRUE);
    this->base.facet.vtable = &moneypunct_short_true_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_short_true_ctor_refs, 8)
mpunct_short* __thiscall moneypunct_short_true_ctor_refs(mpunct_short *this, size_t refs)
{
    mpunct_short_ctor_refs(this, refs, TRUE);
    this->base.facet.vtable = &moneypunct_short_true_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_short_true_ctor_default, 4)
void __thiscall moneypunct_short_true_ctor_default(mpunct_short *this)
{
    moneypunct_short_true_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(moneypunct_short_false_ctor_locinfo, 12)
mpunct_short* __thiscall moneypunct_short_false_ctor_locinfo(mpunct_short *this, const _Locinfo *locinfo, size_t refs)
{
    mpunct_short_ctor_locinfo(this, locinfo, refs, FALSE);
    this->base.facet.vtable = &moneypunct_short_false_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_short_false_ctor_refs, 8)
mpunct_short* __thiscall moneypunct_short_false_ctor_refs(mpunct_short *this, size_t refs)
{
    mpunct_short_ctor_refs(this, refs, FALSE);
    this->base.facet.vtable = &moneypunct_short_false_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(moneypunct_short_false_ctor_default, 4)
void __thiscall moneypunct_short_false_ctor_default(mpunct_short *this)
{
    moneypunct_short_false_ctor_refs(this, 0);
}

DEFINE_RTTI_DATA(moneypunct_char_true, 0, ".?AV?$moneypunct@D$00@std@@", mpunct_char_rtti_base_descriptor, money_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)
DEFINE_RTTI_DATA(moneypunct_char_false, 0, ".?AV?$moneypunct@D$0A@@std@@", mpunct_char_rtti_base_descriptor, money_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)
DEFINE_RTTI_DATA(moneypunct_short_true, 0, ".?AV?$moneypunct@G$00@std@@", mpunct_short_rtti_base_descriptor, money_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)
DEFINE_RTTI_DATA(moneypunct_short_false, 0, ".?AV?$moneypunct@G$0A@@std@@", mpunct_short_rtti_base_descriptor, money_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)

/* =========================================================================
 * 8. money_get<char> and money_get<unsigned short>
 * ========================================================================= */

extern const vtable_ptr money_get_char_vtable;
extern const vtable_ptr money_get_short_vtable;

locale_id money_get_char_id  = {0};
locale_id money_get_short_id = {0};

typedef struct {
    locale_facet facet;
    _Cvtvec cvt;
} money_get;

static inline bool istreambuf_char_peek(istreambuf_iterator_char *it, char *out)
{
    if (!it->strbuf) return FALSE;
    if (!it->got)
    {
        int c = basic_streambuf_char_sgetc(it->strbuf);
        if (c == EOF)
        {
            it->strbuf = NULL;
            return FALSE;
        }
        it->val = (char)c;
        it->got = TRUE;
    }
    *out = it->val;
    return TRUE;
}

static inline void istreambuf_char_next(istreambuf_iterator_char *it)
{
    if (!it->strbuf) return;
    if (basic_streambuf_char_sbumpc(it->strbuf) == EOF)
        it->strbuf = NULL;
    it->got = FALSE;
}

static inline bool istreambuf_char_equal(const istreambuf_iterator_char *a, const istreambuf_iterator_char *b)
{
    return (!a->strbuf && !b->strbuf) || (a->strbuf && b->strbuf);
}

static inline bool istreambuf_wchar_peek(istreambuf_iterator_wchar *it, wchar_t *out)
{
    if (!it->strbuf) return FALSE;
    if (!it->got)
    {
        unsigned short c = basic_streambuf_wchar_sgetc(it->strbuf);
        if (c == WEOF)
        {
            it->strbuf = NULL;
            return FALSE;
        }
        it->val = (wchar_t)c;
        it->got = TRUE;
    }
    *out = it->val;
    return TRUE;
}

static inline void istreambuf_wchar_next(istreambuf_iterator_wchar *it)
{
    if (!it->strbuf) return;
    if (basic_streambuf_wchar_sbumpc(it->strbuf) == WEOF)
        it->strbuf = NULL;
    it->got = FALSE;
}

static inline bool istreambuf_wchar_equal(const istreambuf_iterator_wchar *a, const istreambuf_iterator_wchar *b)
{
    return (!a->strbuf && !b->strbuf) || (a->strbuf && b->strbuf);
}

DEFINE_THISCALL_WRAPPER(money_get_char__Init, 8)
void __thiscall money_get_char__Init(money_get *this, const _Locinfo *locinfo)
{
    _Locinfo__Getcvt(locinfo, &this->cvt);
}

DEFINE_THISCALL_WRAPPER(money_get_char_ctor_locinfo, 12)
money_get* __thiscall money_get_char_ctor_locinfo(money_get *this, const _Locinfo *locinfo, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_get_char_vtable;
    money_get_char__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_get_char_ctor_refs, 8)
money_get* __thiscall money_get_char_ctor_refs(money_get *this, size_t refs)
{
    _Locinfo locinfo;
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_get_char_vtable;
    _Locinfo_ctor(&locinfo);
    money_get_char__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_get_char_ctor_default, 4)
void __thiscall money_get_char_ctor_default(money_get *this)
{
    money_get_char_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(money_get_char_dtor, 4)
void __thiscall money_get_char_dtor(money_get *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_THISCALL_WRAPPER(money_get_char_vector_dtor, 8)
void* __thiscall money_get_char_vector_dtor(money_get *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            money_get_char_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        money_get_char_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(money_get_char__Getmfld, 24)
basic_string_char* __thiscall money_get_char__Getmfld(const money_get *this,
        basic_string_char *ret, istreambuf_iterator_char *first,
        istreambuf_iterator_char *last, bool intl, ios_base *base)
{
    const ctype_char *ct = ctype_char_use_facet(IOS_LOCALE(base));
    char ch;
    bool neg = FALSE, has_digits = FALSE;

    MSVCP_basic_string_char_ctor(ret);
    while (!istreambuf_char_equal(first, last) && istreambuf_char_peek(first, &ch))
    {
        if (ctype_char_is_ch(ct, _SPACE, ch))
            istreambuf_char_next(first);
        else
            break;
    }
    if (!istreambuf_char_equal(first, last) && istreambuf_char_peek(first, &ch))
    {
        if (ch == '-')
        {
            neg = TRUE;
            istreambuf_char_next(first);
        }
        else if (ch == '+')
        {
            istreambuf_char_next(first);
        }
    }
    if (neg)
        MSVCP_basic_string_char_append_ch(ret, '-');
    while (!istreambuf_char_equal(first, last) && istreambuf_char_peek(first, &ch))
    {
        if (ch >= '0' && ch <= '9')
        {
            MSVCP_basic_string_char_append_ch(ret, ch);
            has_digits = TRUE;
            istreambuf_char_next(first);
        }
        else if (ch == ',' || ch == '.')
        {
            istreambuf_char_next(first);
        }
        else
            break;
    }
    if (!has_digits)
        MSVCP_basic_string_char_clear(ret);
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_get_char_do_get_str, 40)
istreambuf_iterator_char* __thiscall money_get_char_do_get_str(const money_get *this,
        istreambuf_iterator_char *ret, istreambuf_iterator_char first,
        istreambuf_iterator_char last, bool intl, ios_base *base, int *err,
        basic_string_char *val)
{
    basic_string_char digits;
    money_get_char__Getmfld(this, &digits, &first, &last, intl, base);
    if (MSVCP_basic_string_char_length(&digits) == 0)
        *err |= IOSTATE_failbit;
    else
        MSVCP_basic_string_char_assign(val, &digits);
    MSVCP_basic_string_char_dtor(&digits);
    if (istreambuf_char_equal(&first, &last))
        *err |= IOSTATE_eofbit;
    *ret = first;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_get_char_do_get_ldouble, 40)
istreambuf_iterator_char* __thiscall money_get_char_do_get_ldouble(const money_get *this,
        istreambuf_iterator_char *ret, istreambuf_iterator_char first,
        istreambuf_iterator_char last, bool intl, ios_base *base, int *err,
        double *val)
{
    basic_string_char digits;
    const char *s;
    char *endp = NULL;
    double d;

    money_get_char__Getmfld(this, &digits, &first, &last, intl, base);
    s = MSVCP_basic_string_char_c_str(&digits);
    if (!s[0])
    {
        *err |= IOSTATE_failbit;
    }
    else
    {
        d = strtod(s, &endp);
        if (endp == s)
            *err |= IOSTATE_failbit;
        else
            *val = d;
    }
    MSVCP_basic_string_char_dtor(&digits);
    if (istreambuf_char_equal(&first, &last))
        *err |= IOSTATE_eofbit;
    *ret = first;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_get_char_get_str, 40)
istreambuf_iterator_char* __thiscall money_get_char_get_str(const money_get *this,
        istreambuf_iterator_char *ret, istreambuf_iterator_char first,
        istreambuf_iterator_char last, bool intl, ios_base *base, int *err,
        basic_string_char *val)
{
    return CALL_VTBL_FUNC(this, 4, istreambuf_iterator_char*,
            (const money_get*, istreambuf_iterator_char*, istreambuf_iterator_char,
             istreambuf_iterator_char, bool, ios_base*, int*, basic_string_char*),
            (this, ret, first, last, intl, base, err, val));
}

DEFINE_THISCALL_WRAPPER(money_get_char_get_ldouble, 40)
istreambuf_iterator_char* __thiscall money_get_char_get_ldouble(const money_get *this,
        istreambuf_iterator_char *ret, istreambuf_iterator_char first,
        istreambuf_iterator_char last, bool intl, ios_base *base, int *err,
        double *val)
{
    return CALL_VTBL_FUNC(this, 8, istreambuf_iterator_char*,
            (const money_get*, istreambuf_iterator_char*, istreambuf_iterator_char,
             istreambuf_iterator_char, bool, ios_base*, int*, double*),
            (this, ret, first, last, intl, base, err, val));
}

DEFINE_RTTI_DATA(money_get_char, 0, ".?AV?$money_get@DV?$istreambuf_iterator@DU?$char_traits@D@std@@@std@@@std@@", extra_locale_facet_rtti_base_descriptor)

/* --- money_get<unsigned short> --- */

DEFINE_THISCALL_WRAPPER(money_get_short__Init, 8)
void __thiscall money_get_short__Init(money_get *this, const _Locinfo *locinfo)
{
    _Locinfo__Getcvt(locinfo, &this->cvt);
}

DEFINE_THISCALL_WRAPPER(money_get_short_ctor_locinfo, 12)
money_get* __thiscall money_get_short_ctor_locinfo(money_get *this, const _Locinfo *locinfo, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_get_short_vtable;
    money_get_short__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_get_short_ctor_refs, 8)
money_get* __thiscall money_get_short_ctor_refs(money_get *this, size_t refs)
{
    _Locinfo locinfo;
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_get_short_vtable;
    _Locinfo_ctor(&locinfo);
    money_get_short__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_get_short_ctor_default, 4)
void __thiscall money_get_short_ctor_default(money_get *this)
{
    money_get_short_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(money_get_short_dtor, 4)
void __thiscall money_get_short_dtor(money_get *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_THISCALL_WRAPPER(money_get_short_vector_dtor, 8)
void* __thiscall money_get_short_vector_dtor(money_get *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            money_get_short_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        money_get_short_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(money_get_short__Getmfld, 24)
basic_string_wchar* __thiscall money_get_short__Getmfld(const money_get *this,
        basic_string_wchar *ret, istreambuf_iterator_wchar *first,
        istreambuf_iterator_wchar *last, bool intl, ios_base *base)
{
    const ctype_wchar *ct = ctype_short_use_facet(IOS_LOCALE(base));
    wchar_t ch;
    bool neg = FALSE, has_digits = FALSE;

    MSVCP_basic_string_wchar_ctor(ret);
    while (!istreambuf_wchar_equal(first, last) && istreambuf_wchar_peek(first, &ch))
    {
        if (ctype_wchar_is_ch(ct, _SPACE, ch))
            istreambuf_wchar_next(first);
        else
            break;
    }
    if (!istreambuf_wchar_equal(first, last) && istreambuf_wchar_peek(first, &ch))
    {
        if (ch == '-')
        {
            neg = TRUE;
            istreambuf_wchar_next(first);
        }
        else if (ch == '+')
        {
            istreambuf_wchar_next(first);
        }
    }
    if (neg)
        MSVCP_basic_string_wchar_append_ch(ret, '-');
    while (!istreambuf_wchar_equal(first, last) && istreambuf_wchar_peek(first, &ch))
    {
        if (ch >= '0' && ch <= '9')
        {
            MSVCP_basic_string_wchar_append_ch(ret, ch);
            has_digits = TRUE;
            istreambuf_wchar_next(first);
        }
        else if (ch == ',' || ch == '.')
        {
            istreambuf_wchar_next(first);
        }
        else
            break;
    }
    if (!has_digits)
        MSVCP_basic_string_wchar_clear(ret);
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_get_short_do_get_str, 40)
istreambuf_iterator_wchar* __thiscall money_get_short_do_get_str(const money_get *this,
        istreambuf_iterator_wchar *ret, istreambuf_iterator_wchar first,
        istreambuf_iterator_wchar last, bool intl, ios_base *base, int *err,
        basic_string_wchar *val)
{
    basic_string_wchar digits;
    money_get_short__Getmfld(this, &digits, &first, &last, intl, base);
    if (MSVCP_basic_string_wchar_length(&digits) == 0)
    {
        *err |= IOSTATE_failbit;
    }
    else
    {
        const wchar_t *s = MSVCP_basic_string_wchar_c_str(&digits);
        size_t i, len = MSVCP_basic_string_wchar_length(&digits);
        MSVCP_basic_string_wchar_clear(val);
        for (i = 0; i < len; i++)
            MSVCP_basic_string_wchar_append_ch(val, s[i]);
    }
    MSVCP_basic_string_wchar_dtor(&digits);
    if (istreambuf_wchar_equal(&first, &last))
        *err |= IOSTATE_eofbit;
    *ret = first;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_get_short_do_get_ldouble, 40)
istreambuf_iterator_wchar* __thiscall money_get_short_do_get_ldouble(const money_get *this,
        istreambuf_iterator_wchar *ret, istreambuf_iterator_wchar first,
        istreambuf_iterator_wchar last, bool intl, ios_base *base, int *err,
        double *val)
{
    basic_string_wchar digits;
    const wchar_t *ws;
    size_t i, len;
    char buf[128], *endp = NULL;
    double d;

    money_get_short__Getmfld(this, &digits, &first, &last, intl, base);
    ws = MSVCP_basic_string_wchar_c_str(&digits);
    len = MSVCP_basic_string_wchar_length(&digits);
    if (len == 0)
    {
        *err |= IOSTATE_failbit;
    }
    else
    {
        if (len >= sizeof(buf)) len = sizeof(buf) - 1;
        for (i = 0; i < len; i++)
            buf[i] = (char)ws[i];
        buf[len] = '\0';
        d = strtod(buf, &endp);
        if (endp == buf)
            *err |= IOSTATE_failbit;
        else
            *val = d;
    }
    MSVCP_basic_string_wchar_dtor(&digits);
    if (istreambuf_wchar_equal(&first, &last))
        *err |= IOSTATE_eofbit;
    *ret = first;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_get_short_get_str, 40)
istreambuf_iterator_wchar* __thiscall money_get_short_get_str(const money_get *this,
        istreambuf_iterator_wchar *ret, istreambuf_iterator_wchar first,
        istreambuf_iterator_wchar last, bool intl, ios_base *base, int *err,
        basic_string_wchar *val)
{
    return CALL_VTBL_FUNC(this, 4, istreambuf_iterator_wchar*,
            (const money_get*, istreambuf_iterator_wchar*, istreambuf_iterator_wchar,
             istreambuf_iterator_wchar, bool, ios_base*, int*, basic_string_wchar*),
            (this, ret, first, last, intl, base, err, val));
}

DEFINE_THISCALL_WRAPPER(money_get_short_get_ldouble, 40)
istreambuf_iterator_wchar* __thiscall money_get_short_get_ldouble(const money_get *this,
        istreambuf_iterator_wchar *ret, istreambuf_iterator_wchar first,
        istreambuf_iterator_wchar last, bool intl, ios_base *base, int *err,
        double *val)
{
    return CALL_VTBL_FUNC(this, 8, istreambuf_iterator_wchar*,
            (const money_get*, istreambuf_iterator_wchar*, istreambuf_iterator_wchar,
             istreambuf_iterator_wchar, bool, ios_base*, int*, double*),
            (this, ret, first, last, intl, base, err, val));
}

DEFINE_RTTI_DATA(money_get_short, 0, ".?AV?$money_get@GV?$istreambuf_iterator@GU?$char_traits@G@std@@@std@@@std@@", extra_locale_facet_rtti_base_descriptor)

/* =========================================================================
 * 9. money_put<char> and money_put<unsigned short>
 * ========================================================================= */

extern const vtable_ptr money_put_char_vtable;
extern const vtable_ptr money_put_short_vtable;

locale_id money_put_char_id  = {0};
locale_id money_put_short_id = {0};

typedef struct {
    locale_facet facet;
    _Cvtvec cvt;
} money_put;

DEFINE_THISCALL_WRAPPER(money_put_char__Init, 8)
void __thiscall money_put_char__Init(money_put *this, const _Locinfo *locinfo)
{
    _Locinfo__Getcvt(locinfo, &this->cvt);
}

DEFINE_THISCALL_WRAPPER(money_put_char_ctor_locinfo, 12)
money_put* __thiscall money_put_char_ctor_locinfo(money_put *this, const _Locinfo *locinfo, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_put_char_vtable;
    money_put_char__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_put_char_ctor_refs, 8)
money_put* __thiscall money_put_char_ctor_refs(money_put *this, size_t refs)
{
    _Locinfo locinfo;
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_put_char_vtable;
    _Locinfo_ctor(&locinfo);
    money_put_char__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_put_char_ctor_default, 4)
void __thiscall money_put_char_ctor_default(money_put *this)
{
    money_put_char_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(money_put_char_dtor, 4)
void __thiscall money_put_char_dtor(money_put *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_THISCALL_WRAPPER(money_put_char_vector_dtor, 8)
void* __thiscall money_put_char_vector_dtor(money_put *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            money_put_char_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        money_put_char_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

ostreambuf_iterator_char* __cdecl money_put_char__Put(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, const char *ptr, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++)
        put_char_iter(&dest, ptr[i]);
    *ret = dest;
    return ret;
}

ostreambuf_iterator_char* __cdecl money_put_char__Rep(ostreambuf_iterator_char *ret,
        ostreambuf_iterator_char dest, char c, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++)
        put_char_iter(&dest, c);
    *ret = dest;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_put_char__Putmfld, 48)
ostreambuf_iterator_char* __thiscall money_put_char__Putmfld(const money_put *this,
        ostreambuf_iterator_char *ret, ostreambuf_iterator_char dest, bool intl,
        ios_base *base, char fill, bool neg, basic_string_char val)
{
    const char *s = MSVCP_basic_string_char_c_str(&val);
    size_t len = MSVCP_basic_string_char_length(&val);
    size_t total = len + (neg ? 1 : 0);
    size_t pad = (base->wide > 0 && (size_t)base->wide > total) ? (size_t)base->wide - total : 0;
    int adjust = base->fmtfl & FMTFLAG_adjustfield;
    size_t i;

    base->wide = 0;
    if (adjust != FMTFLAG_left && adjust != FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_char_iter(&dest, fill);
    if (neg)
        put_char_iter(&dest, '-');
    if (adjust == FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_char_iter(&dest, fill);
    for (i = 0; i < len; i++)
        put_char_iter(&dest, s[i]);
    if (adjust == FMTFLAG_left)
        for (i = 0; i < pad; i++) put_char_iter(&dest, fill);

    MSVCP_basic_string_char_dtor(&val);
    *ret = dest;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_put_char_do_put_str, 32)
ostreambuf_iterator_char* __thiscall money_put_char_do_put_str(const money_put *this,
        ostreambuf_iterator_char *ret, ostreambuf_iterator_char dest, bool intl,
        ios_base *base, char fill, const basic_string_char *val)
{
    const char *s = MSVCP_basic_string_char_c_str(val);
    size_t i = 0, len = MSVCP_basic_string_char_length(val);
    bool neg = FALSE;
    basic_string_char digits;

    MSVCP_basic_string_char_ctor(&digits);
    if (i < len && s[i] == '-')
    {
        neg = TRUE;
        i++;
    }
    while (i < len && s[i] >= '0' && s[i] <= '9')
        MSVCP_basic_string_char_append_ch(&digits, s[i++]);
    if (MSVCP_basic_string_char_length(&digits) == 0)
        MSVCP_basic_string_char_append_ch(&digits, '0');

    return money_put_char__Putmfld(this, ret, dest, intl, base, fill, neg, digits);
}

DEFINE_THISCALL_WRAPPER(money_put_char_do_put_ldouble, 36)
ostreambuf_iterator_char* __thiscall money_put_char_do_put_ldouble(const money_put *this,
        ostreambuf_iterator_char *ret, ostreambuf_iterator_char dest, bool intl,
        ios_base *base, char fill, double val)
{
    char buf[128];
    bool neg = FALSE;
    basic_string_char digits;

    if (val < 0)
    {
        neg = TRUE;
        val = -val;
    }
    sprintf(buf, "%.0f", val);
    MSVCP_basic_string_char_ctor_cstr(&digits, buf);
    return money_put_char__Putmfld(this, ret, dest, intl, base, fill, neg, digits);
}

DEFINE_THISCALL_WRAPPER(money_put_char_put_str, 32)
ostreambuf_iterator_char* __thiscall money_put_char_put_str(const money_put *this,
        ostreambuf_iterator_char *ret, ostreambuf_iterator_char dest, bool intl,
        ios_base *base, char fill, const basic_string_char *val)
{
    return CALL_VTBL_FUNC(this, 4, ostreambuf_iterator_char*,
            (const money_put*, ostreambuf_iterator_char*, ostreambuf_iterator_char,
             bool, ios_base*, char, const basic_string_char*),
            (this, ret, dest, intl, base, fill, val));
}

DEFINE_THISCALL_WRAPPER(money_put_char_put_ldouble, 36)
ostreambuf_iterator_char* __thiscall money_put_char_put_ldouble(const money_put *this,
        ostreambuf_iterator_char *ret, ostreambuf_iterator_char dest, bool intl,
        ios_base *base, char fill, double val)
{
    return CALL_VTBL_FUNC(this, 8, ostreambuf_iterator_char*,
            (const money_put*, ostreambuf_iterator_char*, ostreambuf_iterator_char,
             bool, ios_base*, char, double),
            (this, ret, dest, intl, base, fill, val));
}

DEFINE_RTTI_DATA(money_put_char, 0, ".?AV?$money_put@DV?$ostreambuf_iterator@DU?$char_traits@D@std@@@std@@@std@@", extra_locale_facet_rtti_base_descriptor)

/* --- money_put<unsigned short> --- */

DEFINE_THISCALL_WRAPPER(money_put_short__Init, 8)
void __thiscall money_put_short__Init(money_put *this, const _Locinfo *locinfo)
{
    _Locinfo__Getcvt(locinfo, &this->cvt);
}

DEFINE_THISCALL_WRAPPER(money_put_short_ctor_locinfo, 12)
money_put* __thiscall money_put_short_ctor_locinfo(money_put *this, const _Locinfo *locinfo, size_t refs)
{
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_put_short_vtable;
    money_put_short__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_put_short_ctor_refs, 8)
money_put* __thiscall money_put_short_ctor_refs(money_put *this, size_t refs)
{
    _Locinfo locinfo;
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &money_put_short_vtable;
    _Locinfo_ctor(&locinfo);
    money_put_short__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(money_put_short_ctor_default, 4)
void __thiscall money_put_short_ctor_default(money_put *this)
{
    money_put_short_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(money_put_short_dtor, 4)
void __thiscall money_put_short_dtor(money_put *this)
{
    locale_facet_dtor(&this->facet);
}

DEFINE_THISCALL_WRAPPER(money_put_short_vector_dtor, 8)
void* __thiscall money_put_short_vector_dtor(money_put *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            money_put_short_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        money_put_short_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

ostreambuf_iterator_wchar* __cdecl money_put_short__Put(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, const wchar_t *ptr, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++)
        put_wchar_iter(&dest, ptr[i]);
    *ret = dest;
    return ret;
}

ostreambuf_iterator_wchar* __cdecl money_put_short__Rep(ostreambuf_iterator_wchar *ret,
        ostreambuf_iterator_wchar dest, wchar_t c, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++)
        put_wchar_iter(&dest, c);
    *ret = dest;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_put_short__Putmfld, 48)
ostreambuf_iterator_wchar* __thiscall money_put_short__Putmfld(const money_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest, bool intl,
        ios_base *base, wchar_t fill, bool neg, basic_string_wchar val)
{
    const wchar_t *s = MSVCP_basic_string_wchar_c_str(&val);
    size_t len = MSVCP_basic_string_wchar_length(&val);
    size_t total = len + (neg ? 1 : 0);
    size_t pad = (base->wide > 0 && (size_t)base->wide > total) ? (size_t)base->wide - total : 0;
    int adjust = base->fmtfl & FMTFLAG_adjustfield;
    size_t i;

    base->wide = 0;
    if (adjust != FMTFLAG_left && adjust != FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_wchar_iter(&dest, fill);
    if (neg)
        put_wchar_iter(&dest, '-');
    if (adjust == FMTFLAG_internal)
        for (i = 0; i < pad; i++) put_wchar_iter(&dest, fill);
    for (i = 0; i < len; i++)
        put_wchar_iter(&dest, s[i]);
    if (adjust == FMTFLAG_left)
        for (i = 0; i < pad; i++) put_wchar_iter(&dest, fill);

    MSVCP_basic_string_wchar_dtor(&val);
    *ret = dest;
    return ret;
}

DEFINE_THISCALL_WRAPPER(money_put_short_do_put_str, 32)
ostreambuf_iterator_wchar* __thiscall money_put_short_do_put_str(const money_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest, bool intl,
        ios_base *base, wchar_t fill, const basic_string_wchar *val)
{
    const wchar_t *s = MSVCP_basic_string_wchar_c_str(val);
    size_t i = 0, len = MSVCP_basic_string_wchar_length(val);
    bool neg = FALSE;
    basic_string_wchar digits;

    MSVCP_basic_string_wchar_ctor(&digits);
    if (i < len && s[i] == '-')
    {
        neg = TRUE;
        i++;
    }
    while (i < len && s[i] >= '0' && s[i] <= '9')
        MSVCP_basic_string_wchar_append_ch(&digits, s[i++]);
    if (MSVCP_basic_string_wchar_length(&digits) == 0)
        MSVCP_basic_string_wchar_append_ch(&digits, '0');

    return money_put_short__Putmfld(this, ret, dest, intl, base, fill, neg, digits);
}

DEFINE_THISCALL_WRAPPER(money_put_short_do_put_ldouble, 36)
ostreambuf_iterator_wchar* __thiscall money_put_short_do_put_ldouble(const money_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest, bool intl,
        ios_base *base, wchar_t fill, double val)
{
    char buf[128];
    bool neg = FALSE;
    size_t i;
    basic_string_wchar digits;

    if (val < 0)
    {
        neg = TRUE;
        val = -val;
    }
    sprintf(buf, "%.0f", val);
    MSVCP_basic_string_wchar_ctor(&digits);
    for (i = 0; buf[i]; i++)
        MSVCP_basic_string_wchar_append_ch(&digits, (unsigned char)buf[i]);
    return money_put_short__Putmfld(this, ret, dest, intl, base, fill, neg, digits);
}

DEFINE_THISCALL_WRAPPER(money_put_short_put_str, 32)
ostreambuf_iterator_wchar* __thiscall money_put_short_put_str(const money_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest, bool intl,
        ios_base *base, wchar_t fill, const basic_string_wchar *val)
{
    return CALL_VTBL_FUNC(this, 4, ostreambuf_iterator_wchar*,
            (const money_put*, ostreambuf_iterator_wchar*, ostreambuf_iterator_wchar,
             bool, ios_base*, wchar_t, const basic_string_wchar*),
            (this, ret, dest, intl, base, fill, val));
}

DEFINE_THISCALL_WRAPPER(money_put_short_put_ldouble, 36)
ostreambuf_iterator_wchar* __thiscall money_put_short_put_ldouble(const money_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest, bool intl,
        ios_base *base, wchar_t fill, double val)
{
    return CALL_VTBL_FUNC(this, 8, ostreambuf_iterator_wchar*,
            (const money_put*, ostreambuf_iterator_wchar*, ostreambuf_iterator_wchar,
             bool, ios_base*, wchar_t, double),
            (this, ret, dest, intl, base, fill, val));
}

DEFINE_RTTI_DATA(money_put_short, 0, ".?AV?$money_put@GV?$ostreambuf_iterator@GU?$char_traits@G@std@@@std@@@std@@", extra_locale_facet_rtti_base_descriptor)

/* =========================================================================
 * 10. messages<char> and messages<unsigned short>
 * ========================================================================= */

extern const vtable_ptr messages_char_vtable;
extern const vtable_ptr messages_short_vtable;

locale_id messages_char_id  = {0};
locale_id messages_short_id = {0};

typedef struct {
    messages_base base;
} messages_facet;

DEFINE_THISCALL_WRAPPER(messages_char__Init, 8)
void __thiscall messages_char__Init(messages_facet *this, const _Locinfo *locinfo)
{
    TRACE("(%p %p)\n", this, locinfo);
}

DEFINE_THISCALL_WRAPPER(messages_char_ctor_locinfo, 12)
messages_facet* __thiscall messages_char_ctor_locinfo(messages_facet *this, const _Locinfo *locinfo, size_t refs)
{
    messages_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &messages_char_vtable;
    messages_char__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_char_ctor_refs, 8)
messages_facet* __thiscall messages_char_ctor_refs(messages_facet *this, size_t refs)
{
    _Locinfo locinfo;
    messages_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &messages_char_vtable;
    _Locinfo_ctor(&locinfo);
    messages_char__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_char_ctor_default, 4)
void __thiscall messages_char_ctor_default(messages_facet *this)
{
    messages_char_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(messages_char_dtor, 4)
void __thiscall messages_char_dtor(messages_facet *this)
{
    messages_base_dtor(&this->base);
}

DEFINE_THISCALL_WRAPPER(messages_char_vector_dtor, 8)
void* __thiscall messages_char_vector_dtor(messages_facet *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            messages_char_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        messages_char_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_char_do_open, 12)
int __thiscall messages_char_do_open(const messages_facet *this, const basic_string_char *name, const locale *loc)
{
    return -1;
}

DEFINE_THISCALL_WRAPPER(messages_char_do_get, 24)
basic_string_char* __thiscall messages_char_do_get(const messages_facet *this,
        basic_string_char *ret, int cat, int set, int msgid, const basic_string_char *dflt)
{
    return MSVCP_basic_string_char_copy_ctor(ret, dflt);
}

DEFINE_THISCALL_WRAPPER(messages_char_do_close, 8)
void __thiscall messages_char_do_close(const messages_facet *this, int cat)
{
}

DEFINE_THISCALL_WRAPPER(messages_char_open, 12)
int __thiscall messages_char_open(const messages_facet *this, const basic_string_char *name, const locale *loc)
{
    return CALL_VTBL_FUNC(this, 4, int, (const messages_facet*, const basic_string_char*, const locale*), (this, name, loc));
}

DEFINE_THISCALL_WRAPPER(messages_char_get, 24)
basic_string_char* __thiscall messages_char_get(const messages_facet *this,
        basic_string_char *ret, int cat, int set, int msgid, const basic_string_char *dflt)
{
    return CALL_VTBL_FUNC(this, 8, basic_string_char*,
            (const messages_facet*, basic_string_char*, int, int, int, const basic_string_char*),
            (this, ret, cat, set, msgid, dflt));
}

DEFINE_THISCALL_WRAPPER(messages_char_close, 8)
void __thiscall messages_char_close(const messages_facet *this, int cat)
{
    CALL_VTBL_FUNC(this, 12, void, (const messages_facet*, int), (this, cat));
}

DEFINE_RTTI_DATA(messages_char, 0, ".?AV?$messages@D@std@@", messages_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)

/* --- messages<unsigned short> --- */

DEFINE_THISCALL_WRAPPER(messages_short__Init, 8)
void __thiscall messages_short__Init(messages_facet *this, const _Locinfo *locinfo)
{
    TRACE("(%p %p)\n", this, locinfo);
}

DEFINE_THISCALL_WRAPPER(messages_short_ctor_locinfo, 12)
messages_facet* __thiscall messages_short_ctor_locinfo(messages_facet *this, const _Locinfo *locinfo, size_t refs)
{
    messages_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &messages_short_vtable;
    messages_short__Init(this, locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_short_ctor_refs, 8)
messages_facet* __thiscall messages_short_ctor_refs(messages_facet *this, size_t refs)
{
    _Locinfo locinfo;
    messages_base_ctor_refs(&this->base, refs);
    this->base.facet.vtable = &messages_short_vtable;
    _Locinfo_ctor(&locinfo);
    messages_short__Init(this, &locinfo);
    _Locinfo_dtor(&locinfo);
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_short_ctor_default, 4)
void __thiscall messages_short_ctor_default(messages_facet *this)
{
    messages_short_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(messages_short_dtor, 4)
void __thiscall messages_short_dtor(messages_facet *this)
{
    messages_base_dtor(&this->base);
}

DEFINE_THISCALL_WRAPPER(messages_short_vector_dtor, 8)
void* __thiscall messages_short_vector_dtor(messages_facet *this, unsigned int flags)
{
    if (flags & 2)
    {
        INT_PTR i, *ptr = (INT_PTR*)this - 1;
        for (i = *ptr - 1; i >= 0; i--)
            messages_short_dtor(this + i);
        operator_delete(ptr);
    }
    else
    {
        messages_short_dtor(this);
        if (flags & 1)
            operator_delete(this);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(messages_short_do_open, 12)
int __thiscall messages_short_do_open(const messages_facet *this, const basic_string_char *name, const locale *loc)
{
    return -1;
}

DEFINE_THISCALL_WRAPPER(messages_short_do_get, 24)
basic_string_wchar* __thiscall messages_short_do_get(const messages_facet *this,
        basic_string_wchar *ret, int cat, int set, int msgid, const basic_string_wchar *dflt)
{
    return basic_string_wchar_copy_ctor(ret, dflt);
}

DEFINE_THISCALL_WRAPPER(messages_short_do_close, 8)
void __thiscall messages_short_do_close(const messages_facet *this, int cat)
{
}

DEFINE_THISCALL_WRAPPER(messages_short_open, 12)
int __thiscall messages_short_open(const messages_facet *this, const basic_string_char *name, const locale *loc)
{
    return CALL_VTBL_FUNC(this, 4, int, (const messages_facet*, const basic_string_char*, const locale*), (this, name, loc));
}

DEFINE_THISCALL_WRAPPER(messages_short_get, 24)
basic_string_wchar* __thiscall messages_short_get(const messages_facet *this,
        basic_string_wchar *ret, int cat, int set, int msgid, const basic_string_wchar *dflt)
{
    return CALL_VTBL_FUNC(this, 8, basic_string_wchar*,
            (const messages_facet*, basic_string_wchar*, int, int, int, const basic_string_wchar*),
            (this, ret, cat, set, msgid, dflt));
}

DEFINE_THISCALL_WRAPPER(messages_short_close, 8)
void __thiscall messages_short_close(const messages_facet *this, int cat)
{
    CALL_VTBL_FUNC(this, 12, void, (const messages_facet*, int), (this, cat));
}

DEFINE_RTTI_DATA(messages_short, 0, ".?AV?$messages@G@std@@", messages_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor)

/* =========================================================================
 * 11. Vtables & RTTI Initialization
 * ========================================================================= */

__ASM_BLOCK_BEGIN(msvcp60_extra_vtables)
    __ASM_VTABLE(bad_exception,
            VTABLE_ADD_FUNC(MSVCP_bad_exception_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_exception_what)
            VTABLE_ADD_FUNC(MSVCP_bad_exception__Doraise));
    __ASM_VTABLE(bad_typeid,
            VTABLE_ADD_FUNC(MSVCP_bad_typeid_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_exception_what)
            VTABLE_ADD_FUNC(MSVCP_bad_typeid__Doraise));
    __ASM_VTABLE(non_rtti_object,
            VTABLE_ADD_FUNC(MSVCP_non_rtti_object_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_exception_what)
            VTABLE_ADD_FUNC(MSVCP_bad_typeid__Doraise));
    __ASM_VTABLE(domain_error,
            VTABLE_ADD_FUNC(MSVCP_logic_error_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_logic_error_what)
            VTABLE_ADD_FUNC(MSVCP_domain_error__Doraise));
    __ASM_VTABLE(overflow_error,
            VTABLE_ADD_FUNC(MSVCP_runtime_error_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_runtime_error_what)
            VTABLE_ADD_FUNC(MSVCP_overflow_error__Doraise));
    __ASM_VTABLE(underflow_error,
            VTABLE_ADD_FUNC(MSVCP_runtime_error_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_runtime_error_what)
            VTABLE_ADD_FUNC(MSVCP_underflow_error__Doraise));

    __ASM_VTABLE(extra_time_base,
            VTABLE_ADD_FUNC(locale_facet_vector_dtor));
    __ASM_VTABLE(money_base,
            VTABLE_ADD_FUNC(locale_facet_vector_dtor));
    __ASM_VTABLE(messages_base,
            VTABLE_ADD_FUNC(locale_facet_vector_dtor));

    __ASM_VTABLE(mpunct_char,
            VTABLE_ADD_FUNC(mpunct_char_vector_dtor)
            VTABLE_ADD_FUNC(mpunct_char_do_decimal_point)
            VTABLE_ADD_FUNC(mpunct_char_do_thousands_sep)
            VTABLE_ADD_FUNC(mpunct_char_do_grouping)
            VTABLE_ADD_FUNC(mpunct_char_do_curr_symbol)
            VTABLE_ADD_FUNC(mpunct_char_do_positive_sign)
            VTABLE_ADD_FUNC(mpunct_char_do_negative_sign)
            VTABLE_ADD_FUNC(mpunct_char_do_frac_digits)
            VTABLE_ADD_FUNC(mpunct_char_do_pos_format)
            VTABLE_ADD_FUNC(mpunct_char_do_neg_format));
    __ASM_VTABLE(mpunct_short,
            VTABLE_ADD_FUNC(mpunct_short_vector_dtor)
            VTABLE_ADD_FUNC(mpunct_short_do_decimal_point)
            VTABLE_ADD_FUNC(mpunct_short_do_thousands_sep)
            VTABLE_ADD_FUNC(mpunct_short_do_grouping)
            VTABLE_ADD_FUNC(mpunct_short_do_curr_symbol)
            VTABLE_ADD_FUNC(mpunct_short_do_positive_sign)
            VTABLE_ADD_FUNC(mpunct_short_do_negative_sign)
            VTABLE_ADD_FUNC(mpunct_short_do_frac_digits)
            VTABLE_ADD_FUNC(mpunct_short_do_pos_format)
            VTABLE_ADD_FUNC(mpunct_short_do_neg_format));
    __ASM_VTABLE(moneypunct_char_true,
            VTABLE_ADD_FUNC(mpunct_char_vector_dtor)
            VTABLE_ADD_FUNC(mpunct_char_do_decimal_point)
            VTABLE_ADD_FUNC(mpunct_char_do_thousands_sep)
            VTABLE_ADD_FUNC(mpunct_char_do_grouping)
            VTABLE_ADD_FUNC(mpunct_char_do_curr_symbol)
            VTABLE_ADD_FUNC(mpunct_char_do_positive_sign)
            VTABLE_ADD_FUNC(mpunct_char_do_negative_sign)
            VTABLE_ADD_FUNC(mpunct_char_do_frac_digits)
            VTABLE_ADD_FUNC(mpunct_char_do_pos_format)
            VTABLE_ADD_FUNC(mpunct_char_do_neg_format));
    __ASM_VTABLE(moneypunct_char_false,
            VTABLE_ADD_FUNC(mpunct_char_vector_dtor)
            VTABLE_ADD_FUNC(mpunct_char_do_decimal_point)
            VTABLE_ADD_FUNC(mpunct_char_do_thousands_sep)
            VTABLE_ADD_FUNC(mpunct_char_do_grouping)
            VTABLE_ADD_FUNC(mpunct_char_do_curr_symbol)
            VTABLE_ADD_FUNC(mpunct_char_do_positive_sign)
            VTABLE_ADD_FUNC(mpunct_char_do_negative_sign)
            VTABLE_ADD_FUNC(mpunct_char_do_frac_digits)
            VTABLE_ADD_FUNC(mpunct_char_do_pos_format)
            VTABLE_ADD_FUNC(mpunct_char_do_neg_format));
    __ASM_VTABLE(moneypunct_short_true,
            VTABLE_ADD_FUNC(mpunct_short_vector_dtor)
            VTABLE_ADD_FUNC(mpunct_short_do_decimal_point)
            VTABLE_ADD_FUNC(mpunct_short_do_thousands_sep)
            VTABLE_ADD_FUNC(mpunct_short_do_grouping)
            VTABLE_ADD_FUNC(mpunct_short_do_curr_symbol)
            VTABLE_ADD_FUNC(mpunct_short_do_positive_sign)
            VTABLE_ADD_FUNC(mpunct_short_do_negative_sign)
            VTABLE_ADD_FUNC(mpunct_short_do_frac_digits)
            VTABLE_ADD_FUNC(mpunct_short_do_pos_format)
            VTABLE_ADD_FUNC(mpunct_short_do_neg_format));
    __ASM_VTABLE(moneypunct_short_false,
            VTABLE_ADD_FUNC(mpunct_short_vector_dtor)
            VTABLE_ADD_FUNC(mpunct_short_do_decimal_point)
            VTABLE_ADD_FUNC(mpunct_short_do_thousands_sep)
            VTABLE_ADD_FUNC(mpunct_short_do_grouping)
            VTABLE_ADD_FUNC(mpunct_short_do_curr_symbol)
            VTABLE_ADD_FUNC(mpunct_short_do_positive_sign)
            VTABLE_ADD_FUNC(mpunct_short_do_negative_sign)
            VTABLE_ADD_FUNC(mpunct_short_do_frac_digits)
            VTABLE_ADD_FUNC(mpunct_short_do_pos_format)
            VTABLE_ADD_FUNC(mpunct_short_do_neg_format));

    __ASM_VTABLE(money_get_char,
            VTABLE_ADD_FUNC(money_get_char_vector_dtor)
            VTABLE_ADD_FUNC(money_get_char_do_get_str)
            VTABLE_ADD_FUNC(money_get_char_do_get_ldouble));
    __ASM_VTABLE(money_get_short,
            VTABLE_ADD_FUNC(money_get_short_vector_dtor)
            VTABLE_ADD_FUNC(money_get_short_do_get_str)
            VTABLE_ADD_FUNC(money_get_short_do_get_ldouble));

    __ASM_VTABLE(money_put_char,
            VTABLE_ADD_FUNC(money_put_char_vector_dtor)
            VTABLE_ADD_FUNC(money_put_char_do_put_str)
            VTABLE_ADD_FUNC(money_put_char_do_put_ldouble));
    __ASM_VTABLE(money_put_short,
            VTABLE_ADD_FUNC(money_put_short_vector_dtor)
            VTABLE_ADD_FUNC(money_put_short_do_put_str)
            VTABLE_ADD_FUNC(money_put_short_do_put_ldouble));

    __ASM_VTABLE(messages_char,
            VTABLE_ADD_FUNC(messages_char_vector_dtor)
            VTABLE_ADD_FUNC(messages_char_do_open)
            VTABLE_ADD_FUNC(messages_char_do_get)
            VTABLE_ADD_FUNC(messages_char_do_close));
    __ASM_VTABLE(messages_short,
            VTABLE_ADD_FUNC(messages_short_vector_dtor)
            VTABLE_ADD_FUNC(messages_short_do_open)
            VTABLE_ADD_FUNC(messages_short_do_get)
            VTABLE_ADD_FUNC(messages_short_do_close));
__ASM_BLOCK_END

void init_msvcp60_extra(void *base)
{
    INIT_RTTI(extra_exception, base);
    INIT_RTTI(extra_logic_error, base);
    INIT_RTTI(extra_runtime_error, base);
    INIT_RTTI(extra_locale_facet, base);
    INIT_CXX_TYPE(extra_exception, base);
    INIT_CXX_TYPE(extra_logic_error, base);
    INIT_CXX_TYPE(extra_runtime_error, base);

    INIT_RTTI(bad_exception, base);
    INIT_RTTI(bad_typeid, base);
    INIT_RTTI(non_rtti_object, base);
    INIT_RTTI(domain_error, base);
    INIT_RTTI(overflow_error, base);
    INIT_RTTI(underflow_error, base);

    INIT_CXX_TYPE(bad_exception, base);
    INIT_CXX_TYPE(bad_typeid, base);
    INIT_CXX_TYPE(non_rtti_object, base);
    INIT_CXX_TYPE(domain_error, base);
    INIT_CXX_TYPE(overflow_error, base);
    INIT_CXX_TYPE(underflow_error, base);

    INIT_RTTI(extra_time_base, base);
    INIT_RTTI(money_base, base);
    INIT_RTTI(messages_base, base);
    INIT_RTTI(mpunct_char, base);
    INIT_RTTI(mpunct_short, base);
    INIT_RTTI(moneypunct_char_true, base);
    INIT_RTTI(moneypunct_char_false, base);
    INIT_RTTI(moneypunct_short_true, base);
    INIT_RTTI(moneypunct_short_false, base);
    INIT_RTTI(money_get_char, base);
    INIT_RTTI(money_get_short, base);
    INIT_RTTI(money_put_char, base);
    INIT_RTTI(money_put_short, base);
    INIT_RTTI(messages_char, base);
    INIT_RTTI(messages_short, base);
}
