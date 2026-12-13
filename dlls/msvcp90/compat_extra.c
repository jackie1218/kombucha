/*
 * Clean-room C++11/14 runtime extra exports for msvcp100, msvcp110, msvcp120
 *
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

#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "msvcp90.h"
#include "windef.h"
#include "winbase.h"
#include "errhandlingapi.h"
#include "winnls.h"
#include "wine/debug.h"
#include "wine/list.h"

#if _MSVCP_VER >= 100 && _MSVCP_VER <= 120

WINE_DEFAULT_DEBUG_CHANNEL(msvcp);

/* =========================================================================
 * External declarations from msvcp90 parent sources
 * ========================================================================= */

extern const vtable_ptr type_info_vtable;
extern const vtable_ptr exception_vtable;
extern const vtable_ptr runtime_error_vtable;
extern const vtable_ptr system_error_vtable;
#if _MSVCP_VER >= 110
extern const vtable_ptr _Facet_base_vtable;
#endif

extern const vtable_ptr basic_ios_char_vtable;
extern const vtable_ptr basic_ios_wchar_vtable;
extern const vtable_ptr basic_ios_short_vtable;
extern const vtable_ptr basic_streambuf_char_vtable;
extern const vtable_ptr basic_streambuf_wchar_vtable;
extern const vtable_ptr basic_streambuf_short_vtable;
extern const vtable_ptr basic_ostream_char_vtable;
extern const vtable_ptr basic_ostream_wchar_vtable;
extern const vtable_ptr basic_ostream_short_vtable;
extern const vtable_ptr basic_istream_char_vtable;
extern const vtable_ptr basic_istream_wchar_vtable;
extern const vtable_ptr basic_istream_short_vtable;
extern const vtable_ptr basic_iostream_char_vtable;
extern const vtable_ptr basic_iostream_wchar_vtable;
extern const vtable_ptr basic_iostream_short_vtable;

extern const int basic_ostream_char_vbtable[];
extern const int basic_ostream_wchar_vbtable[];
extern const int basic_ostream_short_vbtable[];
extern const int basic_istream_char_vbtable[];
extern const int basic_istream_wchar_vbtable[];
extern const int basic_istream_short_vbtable[];
extern const int basic_iostream_char_vbtable1[];
extern const int basic_iostream_char_vbtable2[];
extern const int basic_iostream_wchar_vbtable1[];
extern const int basic_iostream_wchar_vbtable2[];

/* Exception helpers in msvcp90/exception.c */
typedef const char **exception_name_t;
typedef exception runtime_error;
typedef struct {
    runtime_error base;
    error_code code;
} system_error;

exception* __thiscall MSVCP_exception_ctor(exception*, exception_name_t);
exception* __thiscall exception_copy_ctor(exception*, const exception*);
void __thiscall MSVCP_exception_dtor(exception*);
void* __thiscall MSVCP_exception_vector_dtor(exception*, unsigned int);
const char* __thiscall MSVCP_exception_what(exception*);
runtime_error* __thiscall runtime_error_copy_ctor(runtime_error*, const runtime_error*);
void __thiscall MSVCP_runtime_error_dtor(runtime_error*);
void* __thiscall MSVCP_runtime_error_vector_dtor(runtime_error*, unsigned int);

/* new_handler in msvcp90/misc.c */
typedef void (__cdecl *MSVCP_new_handler_func)(void);
MSVCP_new_handler_func __cdecl set_new_handler(MSVCP_new_handler_func);

/* xtime / mutex in msvcp90/misc.c */
typedef struct {
    __time64_t sec;
    int nsec;
} xtime;

#if _MSVCP_VER >= 110
typedef struct {
    DWORD flags;
    cs cs;
    DWORD thread_id;
    DWORD count;
} *_Mtx_t;

typedef _Mtx_t *_Mtx_arg_t;

int __cdecl _Xtime_diff_to_millis(const xtime*);
int __cdecl _Mtx_trylock(_Mtx_arg_t);
int __cdecl _Mtx_current_owns(_Mtx_arg_t);
#endif

/* Locale / facet / time / num helpers in msvcp90/locale.c */
typedef struct {
    size_t id;
} locale_id;

typedef struct {
    void *timeptr;
} _Timevec;

typedef struct {
    _Lockit lock;
    _Yarn_char days;
    _Yarn_char months;
#if _MSVCP_VER >= 110
    _Yarn_wchar wdays;
    _Yarn_wchar wmonths;
#endif
    _Yarn_char oldlocname;
    _Yarn_char newlocname;
} _Locinfo;

typedef enum {
    DATEORDER_no_order = 0,
    DATEORDER_dmy,
    DATEORDER_mdy,
    DATEORDER_ymd,
    DATEORDER_ydm
} dateorder;

typedef struct {
    locale_facet facet;
    const char *days;
    const char *months;
    dateorder dateorder;
    _Cvtvec cvt;
} time_get_char;

typedef struct {
    locale_facet facet;
    const wchar_t *days;
    const wchar_t *months;
    dateorder dateorder;
    _Cvtvec cvt;
} time_get_wchar;

typedef struct _locale__Locimp {
    locale_facet facet;
    locale_facet **facetvec;
    size_t facet_cnt;
    int catmask;
    bool transparent;
    _Yarn_char name;
} locale__Locimp;

locale_facet* __thiscall locale_facet_ctor_refs(locale_facet*, size_t);
void __thiscall locale_facet_dtor(locale_facet*);
locale_facet* __thiscall locale_facet_vector_dtor(locale_facet*, unsigned int);
#if _MSVCP_VER >= 110
void __thiscall locale_facet__Incref(locale_facet*);
locale_facet* __thiscall locale_facet__Decref(locale_facet*);
#endif

_Timevec* __thiscall _Timevec_ctor_timeptr(_Timevec*, void*);
_Locinfo* __thiscall _Locinfo_ctor_cstr(_Locinfo*, const char*);
void __thiscall _Locinfo_dtor(_Locinfo*);

void __thiscall time_get_char__Init(time_get_char*, const _Locinfo*);
void __thiscall time_get_wchar__Init(time_get_wchar*, const _Locinfo*);
time_get_wchar* __thiscall time_get_wchar_ctor_locinfo(time_get_wchar*, const _Locinfo*, size_t);
time_get_wchar* __thiscall time_get_wchar_ctor_name(time_get_wchar*, const char*, size_t);
time_get_wchar* __thiscall time_get_wchar_ctor_refs(time_get_wchar*, size_t);
time_get_wchar* __thiscall time_get_wchar_vector_dtor(time_get_wchar*, unsigned int);
dateorder __thiscall time_get_wchar_do_date_order(const time_get_wchar*);
istreambuf_iterator_wchar* __thiscall time_get_wchar_do_get_time(const time_get_wchar*,
        istreambuf_iterator_wchar*, istreambuf_iterator_wchar, istreambuf_iterator_wchar,
        ios_base*, int*, struct tm*);
istreambuf_iterator_wchar* __thiscall time_get_wchar_do_get_date(const time_get_wchar*,
        istreambuf_iterator_wchar*, istreambuf_iterator_wchar, istreambuf_iterator_wchar,
        ios_base*, int*, struct tm*);
istreambuf_iterator_wchar* __thiscall time_get_wchar_do_get_weekday(const time_get_wchar*,
        istreambuf_iterator_wchar*, istreambuf_iterator_wchar, istreambuf_iterator_wchar,
        ios_base*, int*, struct tm*);
istreambuf_iterator_wchar* __thiscall time_get_wchar_do_get_monthname(const time_get_wchar*,
        istreambuf_iterator_wchar*, istreambuf_iterator_wchar, istreambuf_iterator_wchar,
        ios_base*, int*, struct tm*);
istreambuf_iterator_wchar* __thiscall time_get_wchar_do_get_year(const time_get_wchar*,
        istreambuf_iterator_wchar*, istreambuf_iterator_wchar, istreambuf_iterator_wchar,
        ios_base*, int*, struct tm*);
istreambuf_iterator_wchar* __thiscall time_get_wchar_do_get(const time_get_wchar*,
        istreambuf_iterator_wchar*, istreambuf_iterator_wchar, istreambuf_iterator_wchar,
        ios_base*, int*, struct tm*, char, char);
int __cdecl time_get_char__Getint(const time_get_char*, istreambuf_iterator_char*,
        istreambuf_iterator_char*, int, int, int*);
int __cdecl time_get_wchar__Getint(const time_get_wchar*, istreambuf_iterator_wchar*,
        istreambuf_iterator_wchar*, int, int, int*);

int __cdecl num_get_char__Getffld(const num_get*, char*, istreambuf_iterator_char*,
        istreambuf_iterator_char*, const locale*);
int __cdecl num_get_wchar__Getffld(const num_get*, char*, istreambuf_iterator_wchar*,
        istreambuf_iterator_wchar*, const locale*);
int __cdecl num_get_short__Getffld(const num_get*, char*, istreambuf_iterator_wchar*,
        istreambuf_iterator_wchar*, const locale*);
int __cdecl num_get_char__Getffldx(const num_get*, char*, istreambuf_iterator_char*,
        istreambuf_iterator_char*, ios_base*, int*);
int __cdecl num_get_wchar__Getffldx(num_get*, char*, istreambuf_iterator_wchar*,
        istreambuf_iterator_wchar*, ios_base*, int*);

/* Stream structs and helpers from msvcp90/ios.c */
typedef struct _basic_ostream_char {
    const int *vbtable;
} basic_ostream_char;

typedef struct _basic_ostream_wchar {
    const int *vbtable;
} basic_ostream_wchar;

typedef struct {
    ios_base base;
    basic_streambuf_char *strbuf;
    basic_ostream_char *stream;
    char fillch;
} basic_ios_char;

typedef struct {
    ios_base base;
    basic_streambuf_wchar *strbuf;
    basic_ostream_wchar *stream;
    wchar_t fillch;
} basic_ios_wchar;

typedef struct {
    const int *vbtable;
    streamsize count;
} basic_istream_char;

typedef struct {
    const int *vbtable;
    streamsize count;
} basic_istream_wchar;

typedef struct {
    basic_istream_char base1;
    basic_ostream_char base2;
} basic_iostream_char;

typedef struct {
    basic_istream_wchar base1;
    basic_ostream_wchar base2;
} basic_iostream_wchar;

#if _MSVCP_VER >= 110
#define INIT_BASIC_IOS_VTORDISP(basic_ios) ((int*)(basic_ios))[-1] = 0
#else
#define INIT_BASIC_IOS_VTORDISP(basic_ios)
#endif

basic_ios_char* __thiscall basic_ios_char_ctor(basic_ios_char*);
basic_ios_wchar* __thiscall basic_ios_wchar_ctor(basic_ios_wchar*);
basic_ios_wchar* __thiscall basic_ios_short_ctor(basic_ios_wchar*);
void __thiscall basic_ios_char_init(basic_ios_char*, basic_streambuf_char*, bool);
void __thiscall basic_ios_wchar_init(basic_ios_wchar*, basic_streambuf_wchar*, bool);
void __thiscall basic_ios_char_swap(basic_ios_char*, basic_ios_char*);
void __thiscall basic_ios_wchar_swap(basic_ios_wchar*, basic_ios_wchar*);
basic_streambuf_wchar* __thiscall basic_ios_wchar_rdbuf_get(const basic_ios_wchar*);
void __thiscall basic_ios_wchar_setstate(basic_ios_wchar*, IOSB_iostate);

basic_streambuf_char* __thiscall basic_streambuf_char_ctor(basic_streambuf_char*);
basic_streambuf_wchar* __thiscall basic_streambuf_wchar_ctor(basic_streambuf_wchar*);
basic_streambuf_wchar* __thiscall basic_streambuf_short_ctor(basic_streambuf_wchar*);
void __thiscall basic_streambuf_char_setp_next(basic_streambuf_char*, char*, char*, char*);
void __thiscall basic_streambuf_char_setg(basic_streambuf_char*, char*, char*, char*);
void __thiscall basic_streambuf_wchar_setp_next(basic_streambuf_wchar*, wchar_t*, wchar_t*, wchar_t*);
void __thiscall basic_streambuf_wchar_setg(basic_streambuf_wchar*, wchar_t*, wchar_t*, wchar_t*);
void __thiscall basic_streambuf_wchar__Lock(basic_streambuf_wchar*);
void __thiscall basic_streambuf_wchar__Unlock(basic_streambuf_wchar*);

void __thiscall basic_ostream_char_swap(basic_ostream_char*, basic_ostream_char*);
void __thiscall basic_ostream_wchar_swap(basic_ostream_wchar*, basic_ostream_wchar*);
void __thiscall basic_istream_char_swap(basic_istream_char*, basic_istream_char*);
void __thiscall basic_istream_wchar_swap(basic_istream_wchar*, basic_istream_wchar*);
void __thiscall basic_iostream_char_swap(basic_iostream_char*, basic_iostream_char*);
void __thiscall basic_iostream_wchar_swap(basic_iostream_wchar*, basic_iostream_wchar*);
bool __thiscall basic_istream_wchar_ipfx(basic_istream_wchar*, bool);

/* =========================================================================
 * 1. Thread / Mutex / Once / TSS / Lock Tags
 * ========================================================================= */

#define THRD_SUCCESS  0
#define THRD_TIMEDOUT 2
#define THRD_BUSY     3
#define THRD_ERROR    4

#if _MSVCP_VER >= 110
int __cdecl _Mtx_timedlock(_Mtx_arg_t mtx, const xtime *xt)
{
    int ret;

    TRACE("(%p %p)\n", mtx, xt);

    for (;;)
    {
        ret = _Mtx_trylock(mtx);
        if (ret == THRD_SUCCESS)
            return THRD_SUCCESS;

        if (!xt || _Xtime_diff_to_millis(xt) <= 0)
            return (ret == THRD_BUSY) ? THRD_TIMEDOUT : ret;

        Sleep(1);
    }
}
#endif

void __cdecl _Mtxinit(CRITICAL_SECTION *cs)
{
    TRACE("(%p)\n", cs);
    InitializeCriticalSectionEx(cs, 4000, 0);
}

void __cdecl _Mtxdst(CRITICAL_SECTION *cs)
{
    TRACE("(%p)\n", cs);
    DeleteCriticalSection(cs);
}

void __cdecl _Mtxlock(CRITICAL_SECTION *cs)
{
    TRACE("(%p)\n", cs);
    EnterCriticalSection(cs);
}

void __cdecl _Mtxunlock(CRITICAL_SECTION *cs)
{
    TRACE("(%p)\n", cs);
    LeaveCriticalSection(cs);
}

void __cdecl DECLSPEC_NORETURN _Thrd_abort(const char *msg)
{
    ERR("%s\n", debugstr_a(msg));
    abort();
}

void __cdecl _Thrd_exit(int res)
{
    TRACE("(%d)\n", res);
    _endthreadex(res);
}

/* _Once: state 0=not started, 1=in progress, 2=completed */
void __cdecl _Once(volatile LONG *cntrl, void (__cdecl *func)(void))
{
    TRACE("(%p %p)\n", cntrl, func);
    if (*cntrl == 2)
        return;

    while (*cntrl != 2)
    {
        if (InterlockedCompareExchange(cntrl, 1, 0) == 0)
        {
            func();
            InterlockedExchange(cntrl, 2);
            return;
        }
        Sleep(0);
    }
}

int __cdecl _Tss_create(unsigned int *key, void (WINAPI *dtor)(void *))
{
    DWORD fls;

    TRACE("(%p %p)\n", key, dtor);
    if (!key)
        return THRD_ERROR;

    fls = FlsAlloc((PFLS_CALLBACK_FUNCTION)dtor);
    if (fls == FLS_OUT_OF_INDEXES)
        return THRD_ERROR;

    *key = (unsigned int)fls;
    return THRD_SUCCESS;
}

int __cdecl _Tss_delete(unsigned int key)
{
    TRACE("(%u)\n", key);
    return FlsFree((DWORD)key) ? THRD_SUCCESS : THRD_ERROR;
}

void* __cdecl _Tss_get(unsigned int key)
{
    return FlsGetValue((DWORD)key);
}

int __cdecl _Tss_set(unsigned int key, void *val)
{
    return FlsSetValue((DWORD)key, val) ? THRD_SUCCESS : THRD_ERROR;
}

/* Lock tag objects (adopt_lock, defer_lock, try_to_lock) */
const char std_adopt_lock = 0;
const char std_defer_lock = 0;
const char std_try_to_lock = 0;

/* _Mutex::_Mutex(_Uninitialized) */
DEFINE_THISCALL_WRAPPER(mutex_ctor_uninitialized, 8)
void* __thiscall mutex_ctor_uninitialized(void *this, int uninitialized)
{
    TRACE("(%p %d)\n", this, uninitialized);
    return this;
}

/* =========================================================================
 * 2. C++ Runtime Helpers (_Atexit, _MP_*, _Rng_abort, _Throw_Cpp_error,
 *    _Xoverflow_error, _Future_error_map, _Get_future_error_what,
 *    _Throw_lock_error, _Throw_resource_error, tr1::_Xbad, get_new_handler,
 *    _GetLocaleForCP)
 * ========================================================================= */

void __cdecl MSVCP__Atexit(void (__cdecl *func)(void))
{
    TRACE("(%p)\n", func);
    if (func)
        _onexit((_onexit_t)func);
}

#define MP_LIMB_MASK 0xffffffffULL

void __cdecl std__MP_Add(ULONGLONG *u, ULONGLONG v)
{
    ULONGLONG carry;
    int i;

    carry = u[0] + (v & MP_LIMB_MASK);
    u[0] = carry & MP_LIMB_MASK;
    carry = (carry >> 32) + u[1] + (v >> 32);
    u[1] = carry & MP_LIMB_MASK;
    carry >>= 32;

    for (i = 2; i < 5 && carry; i++)
    {
        carry += u[i];
        u[i] = carry & MP_LIMB_MASK;
        carry >>= 32;
    }
}

ULONGLONG __cdecl std__MP_Get(ULONGLONG *u)
{
    return (u[1] << 32) + u[0];
}

void __cdecl std__MP_Mul(ULONGLONG *u, ULONGLONG v0, ULONGLONG v1)
{
    ULONGLONG a0 = v0 & MP_LIMB_MASK;
    ULONGLONG a1 = v0 >> 32;
    ULONGLONG b0 = v1 & MP_LIMB_MASK;
    ULONGLONG b1 = v1 >> 32;
    ULONGLONG p0 = a0 * b0;
    ULONGLONG p1 = a0 * b1;
    ULONGLONG p2 = a1 * b0;
    ULONGLONG p3 = a1 * b1;
    ULONGLONG acc;

    u[0] = p0 & MP_LIMB_MASK;

    acc = (p0 >> 32) + (p1 & MP_LIMB_MASK) + (p2 & MP_LIMB_MASK);
    u[1] = acc & MP_LIMB_MASK;

    acc = (acc >> 32) + (p1 >> 32) + (p2 >> 32) + (p3 & MP_LIMB_MASK);
    u[2] = acc & MP_LIMB_MASK;

    acc = (acc >> 32) + (p3 >> 32);
    u[3] = acc & MP_LIMB_MASK;
    u[4] = acc >> 32;
}

void __cdecl std__MP_Rem(ULONGLONG *u, ULONGLONG v)
{
    ULONGLONG rem = 0;
    int limb, bit;

    if (!v)
        return;

    for (limb = 4; limb >= 0; limb--)
    {
        ULONGLONG w = u[limb];
        for (bit = 31; bit >= 0; bit--)
        {
            int overflow = (rem >> 63) & 1;
            rem = (rem << 1) | ((w >> bit) & 1);
            if (overflow || rem >= v)
                rem -= v;
        }
    }

    u[0] = rem & MP_LIMB_MASK;
    u[1] = rem >> 32;
    u[2] = 0;
    u[3] = 0;
    u[4] = 0;
}

void __cdecl DECLSPEC_NORETURN std__Rng_abort(const char *msg)
{
    ERR("%s\n", debugstr_a(msg));
    abort();
}

const char* __cdecl std__Future_error_map(int code)
{
    switch (code)
    {
    case 1: return "broken promise";
    case 2: return "future already retrieved";
    case 3: return "promise already satisfied";
    case 4: return "no state";
    default: return NULL;
    }
}

const char* __cdecl std__Get_future_error_what(int code)
{
    const char *msg = std__Future_error_map(code);
    return msg ? msg : "unknown future error";
}

typedef exception extra_exception;
typedef runtime_error extra_runtime_error;
typedef runtime_error overflow_error;
typedef system_error extra_system_error;
extern const vtable_ptr overflow_error_vtable;

DEFINE_THISCALL_WRAPPER(extra_exception_copy_ctor, 8)
exception* __thiscall extra_exception_copy_ctor(exception *this, const exception *rhs)
{
    return exception_copy_ctor(this, rhs);
}

DEFINE_THISCALL_WRAPPER(extra_runtime_error_copy_ctor, 8)
runtime_error* __thiscall extra_runtime_error_copy_ctor(runtime_error *this, const runtime_error *rhs)
{
    return runtime_error_copy_ctor(this, rhs);
}

DEFINE_THISCALL_WRAPPER(overflow_error_copy_ctor, 8)
overflow_error* __thiscall overflow_error_copy_ctor(overflow_error *this, const overflow_error *rhs)
{
    runtime_error_copy_ctor(this, rhs);
    this->vtable = &overflow_error_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(extra_system_error_copy_ctor, 8)
system_error* __thiscall extra_system_error_copy_ctor(system_error *this, const system_error *rhs)
{
    runtime_error_copy_ctor(&this->base, &rhs->base);
    this->code = rhs->code;
    this->base.vtable = &system_error_vtable;
    return this;
}

DEFINE_RTTI_DATA(extra_exception, 0, ".?AVexception@std@@")
DEFINE_CXX_TYPE(extra_exception, MSVCP_exception_dtor)

DEFINE_RTTI_DATA(extra_runtime_error, 0, ".?AVruntime_error@std@@", extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(extra_runtime_error, MSVCP_runtime_error_dtor, extra_exception_cxx_type_info)

DEFINE_RTTI_DATA(overflow_error, 0, ".?AVoverflow_error@std@@",
        extra_runtime_error_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(overflow_error, MSVCP_runtime_error_dtor,
        extra_runtime_error_cxx_type_info, extra_exception_cxx_type_info)

DEFINE_RTTI_DATA(extra__System_error, 0, ".?AV_System_error@std@@",
        extra_runtime_error_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_RTTI_DATA(extra_system_error, 0, ".?AVsystem_error@std@@",
        extra__System_error_rtti_base_descriptor,
        extra_runtime_error_rtti_base_descriptor, extra_exception_rtti_base_descriptor)
DEFINE_CXX_TYPE(extra_system_error, MSVCP_runtime_error_dtor,
        extra_runtime_error_cxx_type_info, extra_exception_cxx_type_info)

void __cdecl DECLSPEC_NORETURN std__Xoverflow_error(const char *str)
{
    overflow_error e;

    TRACE("(%s)\n", debugstr_a(str));

    INIT_CXX_TYPE(extra_exception, 0);
    INIT_CXX_TYPE(extra_runtime_error, 0);
    MSVCP_exception_ctor(&e, &str);
    e.vtable = &overflow_error_vtable;
    _CxxThrowException(&e, &overflow_error_exception_type);
}

void __cdecl DECLSPEC_NORETURN std__Throw_Cpp_error(int code)
{
    static const struct {
        int err;
        const char *msg;
    } cpp_errors[] = {
        { EDEADLK, "resource deadlock would occur" },
        { EAGAIN,  "resource unavailable try again" },
        { EPERM,   "operation not permitted" },
        { EBUSY,   "device or resource busy" },
        { EINVAL,  "invalid argument" },
        { ESRCH,   "no such process" },
        { ENOMEM,  "not enough memory" },
        { EACCES,  "permission denied" },
    };
    system_error se;
    const char *msg;
    int err;

    TRACE("(%d)\n", code);

    if (code >= 0 && code < ARRAY_SIZE(cpp_errors))
    {
        err = cpp_errors[code].err;
        msg = cpp_errors[code].msg;
    }
    else
    {
        err = EINVAL;
        msg = "unknown error";
    }

    MSVCP_exception_ctor(&se.base, &msg);
    se.code.code = err;
    se.code.category = std_generic_category();
    se.base.vtable = &system_error_vtable;
    _CxxThrowException(&se, &extra_system_error_exception_type);
}

void __cdecl DECLSPEC_NORETURN stdext_threads__Throw_lock_error(void)
{
    TRACE("()\n");
    std__Throw_Cpp_error(2); /* EPERM */
}

void __cdecl DECLSPEC_NORETURN stdext_threads__Throw_resource_error(void)
{
    TRACE("()\n");
    std__Throw_Cpp_error(1); /* EAGAIN */
}

void __cdecl DECLSPEC_NORETURN tr1__Xbad(int code)
{
    TRACE("(%d)\n", code);
    _Xruntime_error("regex error");
}

static CRITICAL_SECTION get_new_handler_cs;
static CRITICAL_SECTION_DEBUG get_new_handler_cs_debug =
{
    0, 0, &get_new_handler_cs,
    { &get_new_handler_cs_debug.ProcessLocksList, &get_new_handler_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": get_new_handler_cs") }
};
static CRITICAL_SECTION get_new_handler_cs = { &get_new_handler_cs_debug, -1, 0, 0, 0, 0 };

MSVCP_new_handler_func __cdecl MSVCP_get_new_handler(void)
{
    MSVCP_new_handler_func handler;

    TRACE("()\n");

    EnterCriticalSection(&get_new_handler_cs);
    handler = set_new_handler(NULL);
    if (handler)
        set_new_handler(handler);
    LeaveCriticalSection(&get_new_handler_cs);
    return handler;
}

_locale_t __cdecl _GetLocaleForCP(unsigned int cp)
{
    char buf[32];

    TRACE("(%u)\n", cp);
    if (!cp)
        return _create_locale(LC_ALL, "C");
    sprintf(buf, ".%u", cp);
    return _create_locale(LC_ALL, buf);
}

/* =========================================================================
 * 3. numeric_limits::max_digits10 static constants (VC2010 / msvcp100)
 * ========================================================================= */

const int numeric_limits_max_digits10_0  = 0;
const int numeric_limits_max_digits10_4  = 4;
const int numeric_limits_max_digits10_6  = 6;
const int numeric_limits_max_digits10_8  = 8;
const int numeric_limits_max_digits10_11 = 11;
const int numeric_limits_max_digits10_17 = 17;
const int numeric_limits_max_digits10_20 = 20;
const int numeric_limits_max_digits10_21 = 21;

/* =========================================================================
 * 4. Utility Classes (_Facet_base, _Iosb, _UShinit)
 * ========================================================================= */

#if _MSVCP_VER >= 110
typedef struct {
    const vtable_ptr *vtable;
} _Facet_base;

DEFINE_THISCALL_WRAPPER(_Facet_base_ctor, 4)
_Facet_base* __thiscall _Facet_base_ctor(_Facet_base *this)
{
    TRACE("(%p)\n", this);
    this->vtable = &_Facet_base_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(_Facet_base_copy_ctor, 8)
_Facet_base* __thiscall _Facet_base_copy_ctor(_Facet_base *this, const _Facet_base *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    this->vtable = &_Facet_base_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(_Facet_base_dtor, 4)
void __thiscall _Facet_base_dtor(_Facet_base *this)
{
    TRACE("(%p)\n", this);
}

DEFINE_THISCALL_WRAPPER(_Facet_base_op_assign, 8)
_Facet_base* __thiscall _Facet_base_op_assign(_Facet_base *this, const _Facet_base *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    return this;
}
#endif

DEFINE_THISCALL_WRAPPER(empty_struct_op_assign, 8)
void* __thiscall empty_struct_op_assign(void *this, const void *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    return this;
}

int _UShinit__Init_cnt = -1;

DEFINE_THISCALL_WRAPPER(_UShinit_ctor, 4)
void* __thiscall _UShinit_ctor(void *this)
{
    TRACE("(%p)\n", this);
    if (_UShinit__Init_cnt < 0)
        _UShinit__Init_cnt = 1;
    else
        _UShinit__Init_cnt++;
    return this;
}

DEFINE_THISCALL_WRAPPER(_UShinit_dtor, 4)
void __thiscall _UShinit_dtor(void *this)
{
    TRACE("(%p)\n", this);
    if (_UShinit__Init_cnt > 0)
        _UShinit__Init_cnt--;
}

/* =========================================================================
 * 5. Stream Classes (basic_ios, basic_streambuf, basic_ostream,
 *    basic_istream, basic_iostream)
 * ========================================================================= */

DEFINE_THISCALL_WRAPPER(basic_ios_char_set_rdbuf, 8)
void __thiscall basic_ios_char_set_rdbuf(basic_ios_char *this, basic_streambuf_char *sb)
{
    TRACE("(%p %p)\n", this, sb);
    this->strbuf = sb;
}

DEFINE_THISCALL_WRAPPER(basic_ios_wchar_set_rdbuf, 8)
void __thiscall basic_ios_wchar_set_rdbuf(basic_ios_wchar *this, basic_streambuf_wchar *sb)
{
    TRACE("(%p %p)\n", this, sb);
    this->strbuf = sb;
}

DEFINE_THISCALL_WRAPPER(basic_ios_char_move, 8)
void __thiscall basic_ios_char_move(basic_ios_char *this, basic_ios_char *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
    {
        this->strbuf = NULL;
        this->stream = NULL;
        basic_ios_char_swap(this, rhs);
    }
}

DEFINE_THISCALL_WRAPPER(basic_ios_wchar_move, 8)
void __thiscall basic_ios_wchar_move(basic_ios_wchar *this, basic_ios_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
    {
        this->strbuf = NULL;
        this->stream = NULL;
        basic_ios_wchar_swap(this, rhs);
    }
}

DEFINE_THISCALL_WRAPPER(basic_streambuf_char_op_assign, 8)
basic_streambuf_char* __thiscall basic_streambuf_char_op_assign(
        basic_streambuf_char *this, const basic_streambuf_char *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
    {
        basic_streambuf_char_setp_next(this, *rhs->pwbuf, *rhs->pwpos, *rhs->pwpos + *rhs->pwsize);
        basic_streambuf_char_setg(this, *rhs->prbuf, *rhs->prpos, *rhs->prpos + *rhs->prsize);
        locale_operator_assign(this->loc, rhs->loc);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_streambuf_char_copy_ctor, 8)
basic_streambuf_char* __thiscall basic_streambuf_char_copy_ctor(
        basic_streambuf_char *this, const basic_streambuf_char *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_streambuf_char_ctor(this);
    return basic_streambuf_char_op_assign(this, rhs);
}

DEFINE_THISCALL_WRAPPER(basic_streambuf_wchar_op_assign, 8)
basic_streambuf_wchar* __thiscall basic_streambuf_wchar_op_assign(
        basic_streambuf_wchar *this, const basic_streambuf_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
    {
        basic_streambuf_wchar_setp_next(this, *rhs->pwbuf, *rhs->pwpos, *rhs->pwpos + *rhs->pwsize);
        basic_streambuf_wchar_setg(this, *rhs->prbuf, *rhs->prpos, *rhs->prpos + *rhs->prsize);
        locale_operator_assign(this->loc, rhs->loc);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_streambuf_wchar_copy_ctor, 8)
basic_streambuf_wchar* __thiscall basic_streambuf_wchar_copy_ctor(
        basic_streambuf_wchar *this, const basic_streambuf_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_streambuf_wchar_ctor(this);
    return basic_streambuf_wchar_op_assign(this, rhs);
}

DEFINE_THISCALL_WRAPPER(basic_streambuf_short_copy_ctor, 8)
basic_streambuf_wchar* __thiscall basic_streambuf_short_copy_ctor(
        basic_streambuf_wchar *this, const basic_streambuf_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_streambuf_short_ctor(this);
    return basic_streambuf_wchar_op_assign(this, rhs);
}

static inline basic_ios_char* ostream_char_get_ios(basic_ostream_char *this)
{
    return (basic_ios_char*)((char*)this + this->vbtable[1]);
}

static inline basic_ios_wchar* ostream_wchar_get_ios(basic_ostream_wchar *this)
{
    return (basic_ios_wchar*)((char*)this + this->vbtable[1]);
}

static inline basic_ios_char* istream_char_get_ios(basic_istream_char *this)
{
    return (basic_ios_char*)((char*)this + this->vbtable[1]);
}

static inline basic_ios_wchar* istream_wchar_get_ios(basic_istream_wchar *this)
{
    return (basic_ios_wchar*)((char*)this + this->vbtable[1]);
}

DEFINE_THISCALL_WRAPPER(basic_ostream_char_move_ctor, 12)
basic_ostream_char* __thiscall basic_ostream_char_move_ctor(
        basic_ostream_char *this, basic_ostream_char *rhs, bool virt_init)
{
    basic_ios_char *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->vbtable = basic_ostream_char_vbtable;
        base = ostream_char_get_ios(this);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_char_ctor(base);
    }
    else
    {
        base = ostream_char_get_ios(this);
    }

    base->base.vtable = &basic_ostream_char_vtable;
    basic_ios_char_init(base, NULL, FALSE);
    basic_ios_char_move(base, ostream_char_get_ios(rhs));
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_ostream_wchar_move_ctor, 12)
basic_ostream_wchar* __thiscall basic_ostream_wchar_move_ctor(
        basic_ostream_wchar *this, basic_ostream_wchar *rhs, bool virt_init)
{
    basic_ios_wchar *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->vbtable = basic_ostream_wchar_vbtable;
        base = ostream_wchar_get_ios(this);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_wchar_ctor(base);
    }
    else
    {
        base = ostream_wchar_get_ios(this);
    }

    base->base.vtable = &basic_ostream_wchar_vtable;
    basic_ios_wchar_init(base, NULL, FALSE);
    basic_ios_wchar_move(base, ostream_wchar_get_ios(rhs));
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_ostream_short_move_ctor, 12)
basic_ostream_wchar* __thiscall basic_ostream_short_move_ctor(
        basic_ostream_wchar *this, basic_ostream_wchar *rhs, bool virt_init)
{
    basic_ios_wchar *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->vbtable = basic_ostream_short_vbtable;
        base = ostream_wchar_get_ios(this);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_short_ctor(base);
    }
    else
    {
        base = ostream_wchar_get_ios(this);
    }

    base->base.vtable = &basic_ostream_short_vtable;
    basic_ios_wchar_init(base, NULL, FALSE);
    basic_ios_wchar_move(base, ostream_wchar_get_ios(rhs));
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_ostream_char_move_op_assign, 8)
basic_ostream_char* __thiscall basic_ostream_char_move_op_assign(
        basic_ostream_char *this, basic_ostream_char *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_ostream_char_swap(this, rhs);
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_ostream_wchar_move_op_assign, 8)
basic_ostream_wchar* __thiscall basic_ostream_wchar_move_op_assign(
        basic_ostream_wchar *this, basic_ostream_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_ostream_wchar_swap(this, rhs);
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_istream_char_move_ctor, 12)
basic_istream_char* __thiscall basic_istream_char_move_ctor(
        basic_istream_char *this, basic_istream_char *rhs, bool virt_init)
{
    basic_ios_char *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->vbtable = basic_istream_char_vbtable;
        base = istream_char_get_ios(this);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_char_ctor(base);
    }
    else
    {
        base = istream_char_get_ios(this);
    }

    base->base.vtable = &basic_istream_char_vtable;
    basic_ios_char_init(base, NULL, FALSE);
    this->count = rhs->count;
    rhs->count = 0;
    basic_ios_char_move(base, istream_char_get_ios(rhs));
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_istream_wchar_move_ctor, 12)
basic_istream_wchar* __thiscall basic_istream_wchar_move_ctor(
        basic_istream_wchar *this, basic_istream_wchar *rhs, bool virt_init)
{
    basic_ios_wchar *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->vbtable = basic_istream_wchar_vbtable;
        base = istream_wchar_get_ios(this);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_wchar_ctor(base);
    }
    else
    {
        base = istream_wchar_get_ios(this);
    }

    base->base.vtable = &basic_istream_wchar_vtable;
    basic_ios_wchar_init(base, NULL, FALSE);
    this->count = rhs->count;
    rhs->count = 0;
    basic_ios_wchar_move(base, istream_wchar_get_ios(rhs));
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_istream_short_move_ctor, 12)
basic_istream_wchar* __thiscall basic_istream_short_move_ctor(
        basic_istream_wchar *this, basic_istream_wchar *rhs, bool virt_init)
{
    basic_ios_wchar *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->vbtable = basic_istream_short_vbtable;
        base = istream_wchar_get_ios(this);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_short_ctor(base);
    }
    else
    {
        base = istream_wchar_get_ios(this);
    }

    base->base.vtable = &basic_istream_short_vtable;
    basic_ios_wchar_init(base, NULL, FALSE);
    this->count = rhs->count;
    rhs->count = 0;
    basic_ios_wchar_move(base, istream_wchar_get_ios(rhs));
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_istream_char_move_op_assign, 8)
basic_istream_char* __thiscall basic_istream_char_move_op_assign(
        basic_istream_char *this, basic_istream_char *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_istream_char_swap(this, rhs);
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_istream_wchar_move_op_assign, 8)
basic_istream_wchar* __thiscall basic_istream_wchar_move_op_assign(
        basic_istream_wchar *this, basic_istream_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_istream_wchar_swap(this, rhs);
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_iostream_char_move_ctor, 12)
basic_iostream_char* __thiscall basic_iostream_char_move_ctor(
        basic_iostream_char *this, basic_iostream_char *rhs, bool virt_init)
{
    basic_ios_char *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->base1.vbtable = basic_iostream_char_vbtable1;
        this->base2.vbtable = basic_iostream_char_vbtable2;
        base = istream_char_get_ios(&this->base1);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_char_ctor(base);
    }
    else
    {
        base = istream_char_get_ios(&this->base1);
    }

    basic_istream_char_move_ctor(&this->base1, &rhs->base1, FALSE);
    base->base.vtable = &basic_iostream_char_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_iostream_wchar_move_ctor, 12)
basic_iostream_wchar* __thiscall basic_iostream_wchar_move_ctor(
        basic_iostream_wchar *this, basic_iostream_wchar *rhs, bool virt_init)
{
    basic_ios_wchar *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->base1.vbtable = basic_iostream_wchar_vbtable1;
        this->base2.vbtable = basic_iostream_wchar_vbtable2;
        base = istream_wchar_get_ios(&this->base1);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_wchar_ctor(base);
    }
    else
    {
        base = istream_wchar_get_ios(&this->base1);
    }

    basic_istream_wchar_move_ctor(&this->base1, &rhs->base1, FALSE);
    base->base.vtable = &basic_iostream_wchar_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_iostream_short_move_ctor, 12)
basic_iostream_wchar* __thiscall basic_iostream_short_move_ctor(
        basic_iostream_wchar *this, basic_iostream_wchar *rhs, bool virt_init)
{
    basic_ios_wchar *base;

    TRACE("(%p %p %d)\n", this, rhs, virt_init);

    if (virt_init)
    {
        this->base1.vbtable = basic_iostream_wchar_vbtable1;
        this->base2.vbtable = basic_iostream_wchar_vbtable2;
        base = istream_wchar_get_ios(&this->base1);
        INIT_BASIC_IOS_VTORDISP(base);
        basic_ios_short_ctor(base);
    }
    else
    {
        base = istream_wchar_get_ios(&this->base1);
    }

    basic_istream_short_move_ctor(&this->base1, &rhs->base1, FALSE);
    base->base.vtable = &basic_iostream_short_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_iostream_char_move_op_assign, 8)
basic_iostream_char* __thiscall basic_iostream_char_move_op_assign(
        basic_iostream_char *this, basic_iostream_char *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_iostream_char_swap(this, rhs);
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_iostream_wchar_move_op_assign, 8)
basic_iostream_wchar* __thiscall basic_iostream_wchar_move_op_assign(
        basic_iostream_wchar *this, basic_iostream_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    basic_iostream_wchar_swap(this, rhs);
    return this;
}

DEFINE_THISCALL_WRAPPER(basic_istream_short_read_ushort, 8)
basic_istream_wchar* __thiscall basic_istream_short_read_ushort(
        basic_istream_wchar *this, unsigned short *val)
{
    basic_ios_wchar *base = istream_wchar_get_ios(this);
    basic_streambuf_wchar *sb = basic_ios_wchar_rdbuf_get(base);
    int state = IOSTATE_goodbit;

    TRACE("(%p %p)\n", this, val);

    if (sb)
        basic_streambuf_wchar__Lock(sb);

    if (basic_istream_wchar_ipfx(this, FALSE))
    {
        const num_get *numget = num_get_short_use_facet(IOS_LOCALE(sb));
        istreambuf_iterator_wchar first = { 0 }, last = { 0 };

        first.strbuf = sb;
        num_get_wchar_get_ushort(numget, &last, first, last, &base->base, &state, val);
    }

    if (sb)
        basic_streambuf_wchar__Unlock(sb);

    basic_ios_wchar_setstate(base, state);
    return this;
}

/* =========================================================================
 * 6. Locale / time_base / time_get<G> / num_get / static data
 * ========================================================================= */

locale_id messages_char_id = { 0 };
locale_id messages_short_id = { 0 };
locale_id messages_wchar_id = { 0 };

locale_id money_get_char_id = { 0 };
locale_id money_get_short_id = { 0 };
locale_id money_get_wchar_id = { 0 };

locale_id money_put_char_id = { 0 };
locale_id money_put_short_id = { 0 };
locale_id money_put_wchar_id = { 0 };

locale_id moneypunct_char_true_id = { 0 };
locale_id moneypunct_char_false_id = { 0 };
locale_id moneypunct_short_true_id = { 0 };
locale_id moneypunct_short_false_id = { 0 };
locale_id moneypunct_wchar_true_id = { 0 };
locale_id moneypunct_wchar_false_id = { 0 };

const BOOLEAN moneypunct_intl_true = TRUE;
const BOOLEAN moneypunct_intl_false = FALSE;

locale_id time_get_short_id = { 0 };

const char num_get__Getffld_src[] = "0123456789-+Ee";
const char num_get__Getffldx_src[] = "0123456789ABCDEFabcdef-+XxPp";
const char num_get__Getifld_src[] = "0123456789ABCDEFabcdef-+Xx";

typedef struct {
    locale_facet facet;
} time_base;

extern const vtable_ptr extra_time_base_vtable;
extern const vtable_ptr time_get_short_vtable;

DEFINE_RTTI_DATA(extra__Facet_base, 0, ".?AV_Facet_base@std@@")
DEFINE_RTTI_DATA(extra_locale_facet, 0, ".?AVfacet@locale@std@@", extra__Facet_base_rtti_base_descriptor)
DEFINE_RTTI_DATA(extra_time_base, 0, ".?AUtime_base@std@@",
        extra_locale_facet_rtti_base_descriptor, extra__Facet_base_rtti_base_descriptor)
DEFINE_RTTI_DATA(time_get_short, 0,
        ".?AV?$time_get@GV?$istreambuf_iterator@GU?$char_traits@G@std@@@std@@@std@@",
        extra_time_base_rtti_base_descriptor, extra_locale_facet_rtti_base_descriptor,
        extra__Facet_base_rtti_base_descriptor)

DEFINE_THISCALL_WRAPPER(time_base_ctor_refs, 8)
time_base* __thiscall time_base_ctor_refs(time_base *this, size_t refs)
{
    TRACE("(%p %Iu)\n", this, refs);
    locale_facet_ctor_refs(&this->facet, refs);
    this->facet.vtable = &extra_time_base_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(time_base_ctor, 4)
time_base* __thiscall time_base_ctor(time_base *this)
{
    return time_base_ctor_refs(this, 0);
}

DEFINE_THISCALL_WRAPPER(time_base_dtor, 4)
void __thiscall time_base_dtor(time_base *this)
{
    TRACE("(%p)\n", this);
    locale_facet_dtor(&this->facet);
}

DEFINE_THISCALL_WRAPPER(time_get_short_ctor_locinfo, 12)
time_get_wchar* __thiscall time_get_short_ctor_locinfo(time_get_wchar *this,
        const _Locinfo *locinfo, size_t refs)
{
    TRACE("(%p %p %Iu)\n", this, locinfo, refs);
    time_get_wchar_ctor_locinfo(this, locinfo, refs);
    this->facet.vtable = &time_get_short_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(time_get_short_ctor_name, 12)
time_get_wchar* __thiscall time_get_short_ctor_name(time_get_wchar *this,
        const char *name, size_t refs)
{
    TRACE("(%p %s %Iu)\n", this, debugstr_a(name), refs);
    time_get_wchar_ctor_name(this, name, refs);
    this->facet.vtable = &time_get_short_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(time_get_short_ctor_refs, 8)
time_get_wchar* __thiscall time_get_short_ctor_refs(time_get_wchar *this, size_t refs)
{
    TRACE("(%p %Iu)\n", this, refs);
    time_get_wchar_ctor_refs(this, refs);
    this->facet.vtable = &time_get_short_vtable;
    return this;
}

DEFINE_THISCALL_WRAPPER(time_get_short_ctor, 4)
time_get_wchar* __thiscall time_get_short_ctor(time_get_wchar *this)
{
    return time_get_short_ctor_refs(this, 0);
}

size_t __cdecl time_get_short__Getcat(const locale_facet **facet, const locale *loc)
{
    TRACE("(%p %p)\n", facet, loc);

    if (facet && !*facet)
    {
        _Locinfo locinfo;

        *facet = operator_new(sizeof(time_get_wchar));
        _Locinfo_ctor_cstr(&locinfo, _Yarn_char_c_str(&loc->ptr->name));
        time_get_short_ctor_locinfo((time_get_wchar*)*facet, &locinfo, 0);
        _Locinfo_dtor(&locinfo);
    }

    return LC_TIME;
}

DEFINE_THISCALL_WRAPPER(time_get_char__Getvals_wchar, 12)
void __thiscall time_get_char__Getvals_wchar(time_get_char *this,
        wchar_t unused, const _Locinfo *locinfo)
{
    TRACE("(%p %d %p)\n", this, unused, locinfo);
    time_get_char__Init(this, locinfo);
}

DEFINE_THISCALL_WRAPPER(time_get_wchar__Getvals_wchar, 12)
void __thiscall time_get_wchar__Getvals_wchar(time_get_wchar *this,
        wchar_t unused, const _Locinfo *locinfo)
{
    TRACE("(%p %d %p)\n", this, unused, locinfo);
    time_get_wchar__Init(this, locinfo);
}

int __cdecl time_get_char__Getint_ctype(const time_get_char *this,
        istreambuf_iterator_char *b, istreambuf_iterator_char *e,
        int min_val, int max_val, int *val, const ctype_char *ctype)
{
    return time_get_char__Getint(this, b, e, min_val, max_val, val);
}

int __cdecl time_get_wchar__Getint_ctype(const time_get_wchar *this,
        istreambuf_iterator_wchar *b, istreambuf_iterator_wchar *e,
        int min_val, int max_val, int *val, const ctype_wchar *ctype)
{
    return time_get_wchar__Getint(this, b, e, min_val, max_val, val);
}

#if _MSVCP_VER >= 110
DEFINE_THISCALL_WRAPPER(_Locinfo__W_Gettnames, 8)
_Timevec* __thiscall _Locinfo__W_Gettnames(const _Locinfo *this, _Timevec *ret)
{
    TRACE("(%p %p)\n", this, ret);
    _Timevec_ctor_timeptr(ret, _W_Gettnames());
    return ret;
}
#endif

int __cdecl num_get_char__Getffld_140(const num_get *this, char *dest,
        istreambuf_iterator_char *first, istreambuf_iterator_char *last,
        ios_base *base, int *phex)
{
    TRACE("(%p %p %p %p %p %p)\n", this, dest, first, last, base, phex);
    if ((base->fmtfl & FMTFLAG_floatfield) == FMTFLAG_hexfloat)
        return num_get_char__Getffldx(this, dest, first, last, base, phex);
    if (phex)
        *phex = 0;
    return num_get_char__Getffld(this, dest, first, last, IOS_LOCALE(base));
}

int __cdecl num_get_wchar__Getffld_140(const num_get *this, char *dest,
        istreambuf_iterator_wchar *first, istreambuf_iterator_wchar *last,
        ios_base *base, int *phex)
{
    TRACE("(%p %p %p %p %p %p)\n", this, dest, first, last, base, phex);
    if ((base->fmtfl & FMTFLAG_floatfield) == FMTFLAG_hexfloat)
        return num_get_wchar__Getffldx((num_get*)this, dest, first, last, base, phex);
    if (phex)
        *phex = 0;
    return num_get_wchar__Getffld(this, dest, first, last, IOS_LOCALE(base));
}

int __cdecl num_get_short__Getffld_140(const num_get *this, char *dest,
        istreambuf_iterator_wchar *first, istreambuf_iterator_wchar *last,
        ios_base *base, int *phex)
{
    TRACE("(%p %p %p %p %p %p)\n", this, dest, first, last, base, phex);
    if ((base->fmtfl & FMTFLAG_floatfield) == FMTFLAG_hexfloat)
        return num_get_wchar__Getffldx((num_get*)this, dest, first, last, base, phex);
    if (phex)
        *phex = 0;
    return num_get_short__Getffld(this, dest, first, last, IOS_LOCALE(base));
}

/* =========================================================================
 * 7. Dinkumware Floating-Point & Extended-Precision Helpers
 * ========================================================================= */

double _Zero = 0.0;
float _FZero = 0.0f;

/* sqrt(DBL_EPSILON) = 2^-27, sqrt(FLT_EPSILON) = 2^-12 */
double _Rteps  = 7.450580596923828125e-09;
double _LRteps = 7.450580596923828125e-09;
float  _FRteps = 0.000244140625f;

double _Xbig  = 18.0;
double _LXbig = 18.0;
float  _FXbig = 8.0f;

unsigned short* __cdecl _Plsw(double *px)
{
    return &((unsigned short *)px)[0];
}

unsigned short* __cdecl _Pmsw(double *px)
{
    return &((unsigned short *)px)[3];
}

unsigned short* __cdecl _FPlsw(float *px)
{
    return &((unsigned short *)px)[0];
}

unsigned short* __cdecl _FPmsw(float *px)
{
    return &((unsigned short *)px)[1];
}

double __cdecl _Poly(double x, const double *tab, int n)
{
    double y;

    if (!tab || n < 0)
        return 0.0;
    y = *tab;
    while (--n >= 0)
        y = y * x + *++tab;
    return y;
}

#define FP_FINITE  (-1)
#define FP_ZERO    0
#define FP_INF     1
#define FP_NAN     2

short __cdecl _Dnorm(unsigned short *ps)
{
    short xchar;
    unsigned short sign = ps[3] & 0x8000;

    xchar = 1;
    if ((ps[3] &= 0x000f) != 0 || ps[2] || ps[1] || ps[0])
    {
        for (; ps[3] == 0; xchar -= 16)
        {
            ps[3] = ps[2];
            ps[2] = ps[1];
            ps[1] = ps[0];
            ps[0] = 0;
        }
        for (; ps[3] < 0x0010; xchar--)
        {
            ps[3] = (ps[3] << 1) | (ps[2] >> 15);
            ps[2] = (ps[2] << 1) | (ps[1] >> 15);
            ps[1] = (ps[1] << 1) | (ps[0] >> 15);
            ps[0] <<= 1;
        }
        for (; ps[3] >= 0x0020; xchar++)
        {
            ps[0] = (ps[0] >> 1) | (ps[1] << 15);
            ps[1] = (ps[1] >> 1) | (ps[2] << 15);
            ps[2] = (ps[2] >> 1) | (ps[3] << 15);
            ps[3] >>= 1;
        }
        ps[3] &= 0x000f;
    }
    ps[3] |= sign;
    return xchar;
}

short __cdecl _FDnorm(unsigned short *ps)
{
    short xchar;
    unsigned short sign = ps[1] & 0x8000;

    xchar = 1;
    if ((ps[1] &= 0x007f) != 0 || ps[0])
    {
        if (ps[1] == 0)
        {
            ps[1] = ps[0];
            ps[0] = 0;
            xchar -= 16;
        }
        for (; ps[1] < 0x0080; xchar--)
        {
            ps[1] = (ps[1] << 1) | (ps[0] >> 15);
            ps[0] <<= 1;
        }
        for (; ps[1] >= 0x0100; xchar++)
        {
            ps[0] = (ps[0] >> 1) | (ps[1] << 15);
            ps[1] >>= 1;
        }
        ps[1] &= 0x007f;
    }
    ps[1] |= sign;
    return xchar;
}

short __cdecl _Dunscale(short *pex, double *px)
{
    unsigned short *ps = (unsigned short *)px;
    short xchar = (ps[3] & 0x7ff0) >> 4;

    if (xchar == 0x7ff)
    {
        *pex = 0;
        return ((ps[3] & 0x000f) || ps[2] || ps[1] || ps[0]) ? FP_NAN : FP_INF;
    }
    if (xchar > 0 || (xchar = _Dnorm(ps)) <= 0)
    {
        if (xchar == 0 && (ps[3] & 0x000f) == 0 && !ps[2] && !ps[1] && !ps[0])
        {
            *pex = 0;
            return FP_ZERO;
        }
        ps[3] = (ps[3] & ~0x7ff0) | (0x3fe << 4);
        *pex = xchar - 0x3fe;
        return FP_FINITE;
    }
    *pex = 0;
    return FP_ZERO;
}

short __cdecl _FDunscale(short *pex, float *px)
{
    unsigned short *ps = (unsigned short *)px;
    short xchar = (ps[1] & 0x7f80) >> 7;

    if (xchar == 0xff)
    {
        *pex = 0;
        return ((ps[1] & 0x007f) || ps[0]) ? FP_NAN : FP_INF;
    }
    if (xchar > 0 || (xchar = _FDnorm(ps)) <= 0)
    {
        if (xchar == 0 && (ps[1] & 0x007f) == 0 && !ps[0])
        {
            *pex = 0;
            return FP_ZERO;
        }
        ps[1] = (ps[1] & ~0x7f80) | (0x7e << 7);
        *pex = xchar - 0x7e;
        return FP_FINITE;
    }
    *pex = 0;
    return FP_ZERO;
}

short __cdecl _Dint(double *px, short xexp)
{
    unsigned short *ps = (unsigned short *)px;
    unsigned short frac;
    short xchar = (ps[3] & 0x7ff0) >> 4;

    if (xchar == 0x7ff)
        return ((ps[3] & 0x000f) || ps[2] || ps[1] || ps[0]) ? FP_NAN : FP_INF;
    if ((ps[3] & 0x7fff) == 0 && !ps[2] && !ps[1] && !ps[0])
        return FP_ZERO;

    xchar = (0x3fe + 53) - xchar - xexp;
    if (xchar <= 0)
        return FP_ZERO;
    if (xchar >= 53)
    {
        ps[3] &= 0x8000;
        ps[2] = ps[1] = ps[0] = 0;
        return FP_FINITE;
    }
    {
        static const unsigned short mask[17] = {
            0x0000, 0x0001, 0x0003, 0x0007, 0x000f, 0x001f, 0x003f, 0x007f,
            0x00ff, 0x01ff, 0x03ff, 0x07ff, 0x0fff, 0x1fff, 0x3fff, 0x7fff, 0xffff
        };
        int idx = 0;
        frac = 0;
        while (xchar >= 16)
        {
            frac |= ps[idx];
            ps[idx] = 0;
            idx++;
            xchar -= 16;
        }
        frac |= ps[idx] & mask[xchar];
        ps[idx] &= ~mask[xchar];
        return frac ? FP_FINITE : FP_ZERO;
    }
}

short __cdecl _FDint(float *px, short xexp)
{
    unsigned short *ps = (unsigned short *)px;
    unsigned short frac;
    short xchar = (ps[1] & 0x7f80) >> 7;

    if (xchar == 0xff)
        return ((ps[1] & 0x007f) || ps[0]) ? FP_NAN : FP_INF;
    if ((ps[1] & 0x7fff) == 0 && !ps[0])
        return FP_ZERO;

    xchar = (0x7e + 24) - xchar - xexp;
    if (xchar <= 0)
        return FP_ZERO;
    if (xchar >= 24)
    {
        ps[1] &= 0x8000;
        ps[0] = 0;
        return FP_FINITE;
    }
    {
        static const unsigned short mask[17] = {
            0x0000, 0x0001, 0x0003, 0x0007, 0x000f, 0x001f, 0x003f, 0x007f,
            0x00ff, 0x01ff, 0x03ff, 0x07ff, 0x0fff, 0x1fff, 0x3fff, 0x7fff, 0xffff
        };
        int idx = 0;
        frac = 0;
        if (xchar >= 16)
        {
            frac |= ps[0];
            ps[0] = 0;
            idx = 1;
            xchar -= 16;
        }
        frac |= ps[idx] & mask[xchar];
        ps[idx] &= ~mask[xchar];
        return frac ? FP_FINITE : FP_ZERO;
    }
}

double __cdecl _Dtento(double *px, long n, int *perr)
{
    double val;

    if (!px)
        return 0.0;
    val = *px;
    if (val == 0.0 || n == 0)
        return val;
    if (n > 350)
    {
        if (perr) *perr |= ERANGE;
        return val < 0.0 ? -HUGE_VAL : HUGE_VAL;
    }
    if (n < -350)
    {
        if (perr) *perr |= ERANGE;
        return val < 0.0 ? -0.0 : 0.0;
    }
    val *= pow(10.0, (double)n);
    if (isinf(val) || val == 0.0)
    {
        if (perr) *perr |= ERANGE;
    }
    return val;
}

float __cdecl _FDtento(float *px, long n, int *perr)
{
    double d;
    float res;

    if (!px)
        return 0.0f;
    d = (double)*px;
    d = _Dtento(&d, n, perr);
    res = (float)d;
    if (isinf(res) || (d != 0.0 && res == 0.0f))
    {
        if (perr) *perr |= ERANGE;
    }
    return res;
}

/* Extended-precision multi-double (_Xp_*) and multi-float (_FXp_*) arithmetic */
double* __cdecl _Xp_setw(double *p, int n, double x)
{
    int i;
    if (n > 0) p[0] = x;
    for (i = 1; i < n; i++) p[i] = 0.0;
    return p;
}

double* __cdecl _Xp_setn(double *p, int n, long x)
{
    return _Xp_setw(p, n, (double)x);
}

double* __cdecl _Xp_movx(double *p, int n, const double *q)
{
    int i;
    for (i = 0; i < n; i++) p[i] = q[i];
    return p;
}

double __cdecl _Xp_getw(const double *p, int n)
{
    double sum = 0.0;
    int i;
    for (i = n - 1; i >= 0; i--)
        sum += p[i];
    return sum;
}

double* __cdecl _Xp_addh(double *p, int n, double x0)
{
    int i;
    double x = x0;

    for (i = 0; i < n && x != 0.0; i++)
    {
        double s = p[i] + x;
        double z = s - p[i];
        double e = (p[i] - (s - z)) + (x - z);
        p[i] = s;
        x = e;
    }
    return p;
}

double* __cdecl _Xp_addx(double *p, int n, const double *q, int m)
{
    int i;
    for (i = 0; i < m; i++)
        _Xp_addh(p, n, q[i]);
    return p;
}

double* __cdecl _Xp_subx(double *p, int n, const double *q, int m)
{
    int i;
    for (i = 0; i < m; i++)
        _Xp_addh(p, n, -q[i]);
    return p;
}

double* __cdecl _Xp_mulh(double *p, int n, double x0)
{
    double acc = _Xp_getw(p, n) * x0;
    return _Xp_setw(p, n, acc);
}

double* __cdecl _Xp_mulx(double *p, int n, const double *q, int m, double *temp)
{
    double a = _Xp_getw(p, n);
    double b = _Xp_getw(q, m);
    return _Xp_setw(p, n, a * b);
}

double* __cdecl _Xp_invx(double *p, int n, double *temp)
{
    double a = _Xp_getw(p, n);
    return _Xp_setw(p, n, 1.0 / a);
}

double* __cdecl _Xp_sqrtx(double *p, int n, double *temp)
{
    double a = _Xp_getw(p, n);
    return _Xp_setw(p, n, sqrt(a));
}

double* __cdecl _Xp_ldexpx(double *p, int n, int m)
{
    int i;
    for (i = 0; i < n; i++)
        p[i] = ldexp(p[i], m);
    return p;
}

float* __cdecl _FXp_setw(float *p, int n, float x)
{
    int i;
    if (n > 0) p[0] = x;
    for (i = 1; i < n; i++) p[i] = 0.0f;
    return p;
}

float* __cdecl _FXp_setn(float *p, int n, long x)
{
    return _FXp_setw(p, n, (float)x);
}

float* __cdecl _FXp_movx(float *p, int n, const float *q)
{
    int i;
    for (i = 0; i < n; i++) p[i] = q[i];
    return p;
}

float __cdecl _FXp_getw(const float *p, int n)
{
    double sum = 0.0;
    int i;
    for (i = n - 1; i >= 0; i--)
        sum += (double)p[i];
    return (float)sum;
}

float* __cdecl _FXp_addh(float *p, int n, float x0)
{
    int i;
    float x = x0;

    for (i = 0; i < n && x != 0.0f; i++)
    {
        float s = p[i] + x;
        float z = s - p[i];
        float e = (p[i] - (s - z)) + (x - z);
        p[i] = s;
        x = e;
    }
    return p;
}

float* __cdecl _FXp_addx(float *p, int n, const float *q, int m)
{
    int i;
    for (i = 0; i < m; i++)
        _FXp_addh(p, n, q[i]);
    return p;
}

float* __cdecl _FXp_subx(float *p, int n, const float *q, int m)
{
    int i;
    for (i = 0; i < m; i++)
        _FXp_addh(p, n, -q[i]);
    return p;
}

float* __cdecl _FXp_mulh(float *p, int n, float x0)
{
    float acc = _FXp_getw(p, n) * x0;
    return _FXp_setw(p, n, acc);
}

float* __cdecl _FXp_mulx(float *p, int n, const float *q, int m, float *temp)
{
    double a = (double)_FXp_getw(p, n);
    double b = (double)_FXp_getw(q, m);
    return _FXp_setw(p, n, (float)(a * b));
}

float* __cdecl _FXp_invx(float *p, int n, float *temp)
{
    double a = (double)_FXp_getw(p, n);
    return _FXp_setw(p, n, (float)(1.0 / a));
}

float* __cdecl _FXp_sqrtx(float *p, int n, float *temp)
{
    double a = (double)_FXp_getw(p, n);
    return _FXp_setw(p, n, (float)sqrt(a));
}

float* __cdecl _FXp_ldexpx(float *p, int n, int m)
{
    int i;
    for (i = 0; i < n; i++)
        p[i] = (float)ldexp((double)p[i], m);
    return p;
}

/* Dinkumware _Stopfx / _Stoflt / _Stoxflt */
#define FL_ERR 0
#define FL_DEC 1
#define FL_HEX 2
#define FL_INF 3
#define FL_NAN 4
#define FL_NEG 8

int __cdecl _Stopfx(const char **ps, char **endptr)
{
    const char *s = *ps;
    int code = 0;

    while (isspace((unsigned char)*s))
        s++;
    if (*s == '-') { code = FL_NEG; s++; }
    else if (*s == '+') { s++; }

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        *ps = s + 2;
        return code | FL_HEX;
    }
    if ((s[0] == 'i' || s[0] == 'I') && (s[1] == 'n' || s[1] == 'N') && (s[2] == 'f' || s[2] == 'F'))
    {
        s += 3;
        if ((s[0] == 'i' || s[0] == 'I') && (s[1] == 'n' || s[1] == 'N') && (s[2] == 'i' || s[2] == 'I')
            && (s[3] == 't' || s[3] == 'T') && (s[4] == 'y' || s[4] == 'Y'))
            s += 5;
        if (endptr) *endptr = (char *)s;
        *ps = s;
        return code | FL_INF;
    }
    if ((s[0] == 'n' || s[0] == 'N') && (s[1] == 'a' || s[1] == 'A') && (s[2] == 'n' || s[2] == 'N'))
    {
        s += 3;
        if (*s == '(')
        {
            const char *p = s + 1;
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            if (*p == ')') s = p + 1;
        }
        if (endptr) *endptr = (char *)s;
        *ps = s;
        return code | FL_NAN;
    }
    *ps = s;
    return code | FL_DEC;
}

int __cdecl _Stoflt(const char *s0, const char *s, char **endptr, long lo[], int maxsig)
{
    const char *p = s;
    int seen = 0, sig = 0, lo_idx = 1;
    long exp_adj = 0;
    char point = *localeconv()->decimal_point;
    int i;

    for (i = 0; i <= maxsig; i++) lo[i] = 0;

    while (*p == '0') { seen = 1; p++; }
    while (isdigit((unsigned char)*p))
    {
        seen = 1;
        if (sig < maxsig * 9)
        {
            int g = 1 + (sig / 9);
            lo[g] = lo[g] * 10 + (*p - '0');
            sig++;
            if (g > lo_idx) lo_idx = g;
        }
        else
            exp_adj++;
        p++;
    }
    if (*p == point)
    {
        p++;
        if (sig == 0)
        {
            while (*p == '0') { seen = 1; exp_adj--; p++; }
        }
        while (isdigit((unsigned char)*p))
        {
            seen = 1;
            if (sig < maxsig * 9)
            {
                int g = 1 + (sig / 9);
                lo[g] = lo[g] * 10 + (*p - '0');
                sig++;
                exp_adj--;
                if (g > lo_idx) lo_idx = g;
            }
            p++;
        }
    }
    if (!seen)
    {
        if (endptr) *endptr = (char *)s0;
        return 0;
    }
    if (*p == 'e' || *p == 'E')
    {
        const char *e = p + 1;
        int neg = 0;
        long ev = 0;
        if (*e == '-') { neg = 1; e++; }
        else if (*e == '+') { e++; }
        if (isdigit((unsigned char)*e))
        {
            while (isdigit((unsigned char)*e))
            {
                if (ev < 1000000) ev = ev * 10 + (*e - '0');
                e++;
            }
            exp_adj += neg ? -ev : ev;
            p = e;
        }
    }
    if (endptr) *endptr = (char *)p;
    lo[0] = exp_adj;
    return sig ? lo_idx : 0;
}

int __cdecl _Stoxflt(const char *s0, const char *s, char **endptr, long lo[], int maxsig)
{
    const char *p = s;
    int seen = 0, sig = 0, lo_idx = 1;
    long exp_adj = 0;
    char point = *localeconv()->decimal_point;
    int i;

    for (i = 0; i <= maxsig; i++) lo[i] = 0;

    while (*p == '0') { seen = 1; p++; }
    while (isxdigit((unsigned char)*p))
    {
        int d = isdigit((unsigned char)*p) ? (*p - '0') : (tolower((unsigned char)*p) - 'a' + 10);
        seen = 1;
        if (sig < maxsig * 7)
        {
            int g = 1 + (sig / 7);
            lo[g] = (lo[g] << 4) | d;
            sig++;
            if (g > lo_idx) lo_idx = g;
        }
        else
            exp_adj += 4;
        p++;
    }
    if (*p == point)
    {
        p++;
        if (sig == 0)
        {
            while (*p == '0') { seen = 1; exp_adj -= 4; p++; }
        }
        while (isxdigit((unsigned char)*p))
        {
            int d = isdigit((unsigned char)*p) ? (*p - '0') : (tolower((unsigned char)*p) - 'a' + 10);
            seen = 1;
            if (sig < maxsig * 7)
            {
                int g = 1 + (sig / 7);
                lo[g] = (lo[g] << 4) | d;
                sig++;
                exp_adj -= 4;
                if (g > lo_idx) lo_idx = g;
            }
            p++;
        }
    }
    if (!seen)
    {
        if (endptr) *endptr = (char *)s0;
        return 0;
    }
    if (*p == 'p' || *p == 'P')
    {
        const char *e = p + 1;
        int neg = 0;
        long ev = 0;
        if (*e == '-') { neg = 1; e++; }
        else if (*e == '+') { e++; }
        if (isdigit((unsigned char)*e))
        {
            while (isdigit((unsigned char)*e))
            {
                if (ev < 1000000) ev = ev * 10 + (*e - '0');
                e++;
            }
            exp_adj += neg ? -ev : ev;
            p = e;
        }
    }
    if (endptr) *endptr = (char *)p;
    lo[0] = exp_adj;
    return sig ? lo_idx : 0;
}

/* =========================================================================
 * 8. Concurrency (NFS_*, _GetCurrentThreadId, task cancellation,
 *    _Concurrent_queue_iterator_base_v4, Concurrency::agent)
 * ========================================================================= */

#define CONCRT_CACHE_LINE_SIZE 64

size_t __cdecl Concurrency_details_NFS_GetLineSize(void)
{
    return CONCRT_CACHE_LINE_SIZE;
}

void* __cdecl Concurrency_details_NFS_Allocate(size_t n_element, size_t element_size, void *hint)
{
    size_t total;
    void *ptr;

    TRACE("(%Iu %Iu %p)\n", n_element, element_size, hint);

    if (element_size && n_element > (~(size_t)0) / element_size)
        _Xmem();

    total = n_element * element_size;
    if (!total)
        total = 1;

    ptr = _aligned_malloc(total, CONCRT_CACHE_LINE_SIZE);
    if (!ptr)
        _Xmem();
    return ptr;
}

void __cdecl Concurrency_details_NFS_Free(void *ptr)
{
    TRACE("(%p)\n", ptr);
    _aligned_free(ptr);
}

unsigned long __cdecl Concurrency_details__GetCurrentThreadId(void)
{
    return GetCurrentThreadId();
}

typedef struct {
    int dummy;
} task_canceled_exc;

DEFINE_THISCALL_WRAPPER(task_canceled_exc_copy_ctor, 8)
task_canceled_exc* __thiscall task_canceled_exc_copy_ctor(task_canceled_exc *this, const task_canceled_exc *rhs)
{
    this->dummy = rhs->dummy;
    return this;
}

DEFINE_THISCALL_WRAPPER(task_canceled_exc_dtor, 4)
void __thiscall task_canceled_exc_dtor(task_canceled_exc *this)
{
}

DEFINE_RTTI_DATA(task_canceled_exc, 0, ".?AVtask_canceled@Concurrency@@")
DEFINE_CXX_TYPE(task_canceled_exc, task_canceled_exc_dtor)

void __cdecl DECLSPEC_NORETURN Concurrency_cancel_current_task(void)
{
    task_canceled_exc e = { 0 };
    TRACE("()\n");
    _CxxThrowException(&e, &task_canceled_exc_exception_type);
}

bool __cdecl Concurrency_is_task_cancellation_requested(void)
{
    return FALSE;
}

/* _Concurrent_queue_iterator_base_v4 (matches msvcp90/details.c layout) */
typedef struct _Page
{
    struct _Page *_Next;
    size_t _Mask;
    char data[1];
} _Page;

typedef struct
{
    LONG lock;
    _Page *head;
    _Page *tail;
    size_t head_pos;
    size_t tail_pos;
} threadsafe_queue;

#define QUEUES_NO 8

typedef struct
{
    size_t tail_pos;
    size_t head_pos;
    threadsafe_queue queues[QUEUES_NO];
} queue_data;

typedef struct
{
    const vtable_ptr *vtable;
    queue_data *data;
    size_t alloc_count;
    size_t item_size;
} _Concurrent_queue_base_v4;

typedef struct
{
    const _Concurrent_queue_base_v4 *queue;
    size_t pos;
} queue_iter_rep;

typedef struct
{
    queue_iter_rep *rep;
    void *item;
} _Concurrent_queue_iterator_base_v4;

static void* queue_iter_find_item(const _Concurrent_queue_base_v4 *q, size_t pos)
{
    const threadsafe_queue *sub;
    size_t sub_id, page_id, cur_page_id;
    const _Page *p;

    if (!q || !q->data || pos >= q->data->tail_pos)
        return NULL;

    sub = &q->data->queues[pos % QUEUES_NO];
    sub_id = pos / QUEUES_NO;
    page_id = sub_id & ~(q->alloc_count - 1);
    cur_page_id = sub->head_pos & ~(q->alloc_count - 1);
    p = sub->head;

    while (p && cur_page_id < page_id)
    {
        p = p->_Next;
        cur_page_id += q->alloc_count;
    }

    if (!p || cur_page_id != page_id)
        return NULL;

    if (!(p->_Mask & ((size_t)1 << (sub_id - page_id))))
        return NULL;

    return (char *)p->data + (sub_id - page_id) * q->item_size;
}

static void queue_iter_sync(_Concurrent_queue_iterator_base_v4 *this)
{
    const _Concurrent_queue_base_v4 *q;

    this->item = NULL;
    if (!this->rep || !this->rep->queue || !this->rep->queue->data)
        return;

    q = this->rep->queue;
    while (this->rep->pos < q->data->tail_pos)
    {
        void *found = queue_iter_find_item(q, this->rep->pos);
        if (found)
        {
            this->item = found;
            return;
        }
        this->rep->pos++;
    }
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4_ctor, 8)
_Concurrent_queue_iterator_base_v4* __thiscall _Concurrent_queue_iterator_base_v4_ctor(
        _Concurrent_queue_iterator_base_v4 *this, const _Concurrent_queue_base_v4 *queue)
{
    TRACE("(%p %p)\n", this, queue);

    this->rep = operator_new(sizeof(*this->rep));
    this->rep->queue = queue;
    this->rep->pos = (queue && queue->data) ? queue->data->head_pos : 0;
    queue_iter_sync(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4_dtor, 4)
void __thiscall _Concurrent_queue_iterator_base_v4_dtor(_Concurrent_queue_iterator_base_v4 *this)
{
    TRACE("(%p)\n", this);
    operator_delete(this->rep);
    this->rep = NULL;
    this->item = NULL;
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4__Advance, 4)
void __thiscall _Concurrent_queue_iterator_base_v4__Advance(_Concurrent_queue_iterator_base_v4 *this)
{
    TRACE("(%p)\n", this);
    if (!this->rep || !this->rep->queue || !this->rep->queue->data)
    {
        this->item = NULL;
        return;
    }
    this->rep->pos++;
    queue_iter_sync(this);
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4__Assign, 8)
void __thiscall _Concurrent_queue_iterator_base_v4__Assign(
        _Concurrent_queue_iterator_base_v4 *this, const _Concurrent_queue_iterator_base_v4 *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this == rhs)
        return;

    if (!rhs->rep)
    {
        operator_delete(this->rep);
        this->rep = NULL;
        this->item = NULL;
        return;
    }

    if (!this->rep)
        this->rep = operator_new(sizeof(*this->rep));
    *this->rep = *rhs->rep;
    this->item = rhs->item;
}

/* Concurrency::agent */
typedef enum
{
    AGENT_STATUS_CREATED = 0,
    AGENT_STATUS_RUNNABLE = 1,
    AGENT_STATUS_STARTED = 2,
    AGENT_STATUS_DONE = 3,
    AGENT_STATUS_CANCELED = 4
} agent_status;

typedef struct
{
    const vtable_ptr *vtable;
} Concurrency_agent;

extern const vtable_ptr Concurrency_agent_vtable;
DEFINE_RTTI_DATA(Concurrency_agent, 0, ".?AVagent@Concurrency@@")

#define call_agent_run(this) CALL_VTBL_FUNC(this, 4, void, (Concurrency_agent*), (this))

struct agent_entry
{
    struct list entry;
    Concurrency_agent *agent;
    void *scheduler;
    void *schedule_group;
    volatile LONG status;
    HANDLE done_event;
    HANDLE thread;
};

static CRITICAL_SECTION agent_table_cs;
static CRITICAL_SECTION_DEBUG agent_table_cs_debug =
{
    0, 0, &agent_table_cs,
    { &agent_table_cs_debug.ProcessLocksList, &agent_table_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": agent_table_cs") }
};
static CRITICAL_SECTION agent_table_cs = { &agent_table_cs_debug, -1, 0, 0, 0, 0 };
static struct list agent_list = LIST_INIT(agent_list);

static struct agent_entry* find_agent_entry_locked(Concurrency_agent *a)
{
    struct agent_entry *e;

    LIST_FOR_EACH_ENTRY(e, &agent_list, struct agent_entry, entry)
    {
        if (e->agent == a)
            return e;
    }
    return NULL;
}

static Concurrency_agent* agent_init_common(Concurrency_agent *this,
        void *sched, void *group)
{
    struct agent_entry *e;

    this->vtable = &Concurrency_agent_vtable;

    e = calloc(1, sizeof(*e));
    if (e)
    {
        e->agent = this;
        e->scheduler = sched;
        e->schedule_group = group;
        e->status = AGENT_STATUS_CREATED;
        e->done_event = CreateEventW(NULL, TRUE, FALSE, NULL);
        EnterCriticalSection(&agent_table_cs);
        list_add_head(&agent_list, &e->entry);
        LeaveCriticalSection(&agent_table_cs);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(agent_ctor, 4)
Concurrency_agent* __thiscall agent_ctor(Concurrency_agent *this)
{
    TRACE("(%p)\n", this);
    return agent_init_common(this, NULL, NULL);
}

DEFINE_THISCALL_WRAPPER(agent_ctor_scheduler, 8)
Concurrency_agent* __thiscall agent_ctor_scheduler(Concurrency_agent *this, void *sched)
{
    TRACE("(%p %p)\n", this, sched);
    return agent_init_common(this, sched, NULL);
}

DEFINE_THISCALL_WRAPPER(agent_ctor_schedule_group, 8)
Concurrency_agent* __thiscall agent_ctor_schedule_group(Concurrency_agent *this, void *group)
{
    TRACE("(%p %p)\n", this, group);
    return agent_init_common(this, NULL, group);
}

DEFINE_THISCALL_WRAPPER(agent_dtor, 4)
void __thiscall agent_dtor(Concurrency_agent *this)
{
    struct agent_entry *e;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e)
        list_remove(&e->entry);
    LeaveCriticalSection(&agent_table_cs);

    if (e)
    {
        if (e->thread)
            CloseHandle(e->thread);
        if (e->done_event)
            CloseHandle(e->done_event);
        free(e);
    }
}

DEFINE_THISCALL_WRAPPER(agent_vector_dtor, 8)
Concurrency_agent* __thiscall agent_vector_dtor(Concurrency_agent *this, unsigned int flags)
{
    agent_dtor(this);
    if (flags & 1)
        operator_delete(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(agent_run_purecall, 4)
void __thiscall agent_run_purecall(Concurrency_agent *this)
{
    ERR("pure virtual agent::run called on %p\n", this);
}

DEFINE_THISCALL_WRAPPER(agent_done, 4)
bool __thiscall agent_done(Concurrency_agent *this)
{
    struct agent_entry *e;
    bool res = FALSE;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e && e->status == AGENT_STATUS_STARTED)
    {
        InterlockedExchange(&e->status, AGENT_STATUS_DONE);
        if (e->done_event)
            SetEvent(e->done_event);
        res = TRUE;
    }
    LeaveCriticalSection(&agent_table_cs);
    return res;
}

static unsigned int WINAPI agent_thread_proc(void *arg)
{
    Concurrency_agent *a = arg;
    struct agent_entry *e;

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(a);
    if (e)
        InterlockedExchange(&e->status, AGENT_STATUS_STARTED);
    LeaveCriticalSection(&agent_table_cs);

    call_agent_run(a);
    agent_done(a);
    return 0;
}

DEFINE_THISCALL_WRAPPER(agent_start, 4)
bool __thiscall agent_start(Concurrency_agent *this)
{
    struct agent_entry *e;
    HANDLE h;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (!e || e->status != AGENT_STATUS_CREATED)
    {
        LeaveCriticalSection(&agent_table_cs);
        return FALSE;
    }

    InterlockedExchange(&e->status, AGENT_STATUS_RUNNABLE);
    h = (HANDLE)_beginthreadex(NULL, 0, agent_thread_proc, this, 0, NULL);
    if (!h)
    {
        InterlockedExchange(&e->status, AGENT_STATUS_CREATED);
        LeaveCriticalSection(&agent_table_cs);
        return FALSE;
    }
    e->thread = h;
    LeaveCriticalSection(&agent_table_cs);
    return TRUE;
}

DEFINE_THISCALL_WRAPPER(agent_cancel, 4)
bool __thiscall agent_cancel(Concurrency_agent *this)
{
    struct agent_entry *e;
    bool res = FALSE;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e && (e->status == AGENT_STATUS_CREATED || e->status == AGENT_STATUS_RUNNABLE))
    {
        InterlockedExchange(&e->status, AGENT_STATUS_CANCELED);
        if (e->done_event)
            SetEvent(e->done_event);
        res = TRUE;
    }
    LeaveCriticalSection(&agent_table_cs);
    return res;
}

DEFINE_THISCALL_WRAPPER(agent_status_get, 4)
agent_status __thiscall agent_status_get(Concurrency_agent *this)
{
    struct agent_entry *e;
    agent_status st = AGENT_STATUS_CREATED;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e)
        st = (agent_status)e->status;
    LeaveCriticalSection(&agent_table_cs);
    return st;
}

DEFINE_THISCALL_WRAPPER(agent_status_port, 4)
void* __thiscall agent_status_port(Concurrency_agent *this)
{
    TRACE("(%p)\n", this);
    return (char *)this + sizeof(void *);
}

agent_status __cdecl agent_wait(Concurrency_agent *a, unsigned int timeout)
{
    HANDLE ev = NULL;
    struct agent_entry *e;

    TRACE("(%p %u)\n", a, timeout);

    if (!a)
        return AGENT_STATUS_CANCELED;

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(a);
    if (e)
        ev = e->done_event;
    LeaveCriticalSection(&agent_table_cs);

    if (ev)
        WaitForSingleObject(ev, timeout);

    return agent_status_get(a);
}

void __cdecl agent_wait_for_all(size_t count, Concurrency_agent **agents,
        agent_status *statuses, unsigned int timeout)
{
    ULONGLONG start = GetTickCount64();
    size_t i;

    TRACE("(%Iu %p %p %u)\n", count, agents, statuses, timeout);

    for (i = 0; i < count; i++)
    {
        unsigned int rem = timeout;
        agent_status st;

        if (timeout != INFINITE)
        {
            ULONGLONG elapsed = GetTickCount64() - start;
            rem = (elapsed >= timeout) ? 0 : (unsigned int)(timeout - elapsed);
        }

        st = agent_wait(agents[i], rem);
        if (statuses)
            statuses[i] = st;
    }
}

void __cdecl agent_wait_for_one(size_t count, Concurrency_agent **agents,
        agent_status *status_out, size_t *index_out, unsigned int timeout)
{
    HANDLE handles[MAXIMUM_WAIT_OBJECTS];
    size_t i, n;
    DWORD wait_res;

    TRACE("(%Iu %p %p %p %u)\n", count, agents, status_out, index_out, timeout);

    if (!count || !agents)
        return;

    n = count < MAXIMUM_WAIT_OBJECTS ? count : MAXIMUM_WAIT_OBJECTS;

    EnterCriticalSection(&agent_table_cs);
    for (i = 0; i < n; i++)
    {
        struct agent_entry *e = find_agent_entry_locked(agents[i]);
        handles[i] = e ? e->done_event : NULL;
    }
    LeaveCriticalSection(&agent_table_cs);

    wait_res = WaitForMultipleObjects((DWORD)n, handles, FALSE, timeout);
    if (wait_res >= WAIT_OBJECT_0 && wait_res < WAIT_OBJECT_0 + n)
    {
        size_t idx = wait_res - WAIT_OBJECT_0;
        if (index_out)
            *index_out = idx;
        if (status_out)
            *status_out = agent_status_get(agents[idx]);
    }
}

/* =========================================================================
 * Vtables
 * ========================================================================= */

__ASM_BLOCK_BEGIN(msvcp_compat_extra_vtables)
    __ASM_VTABLE(overflow_error,
            VTABLE_ADD_FUNC(MSVCP_runtime_error_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_exception_what));
    __ASM_VTABLE(extra_time_base,
            VTABLE_ADD_FUNC(locale_facet_vector_dtor)
#if _MSVCP_VER >= 110
            VTABLE_ADD_FUNC(locale_facet__Incref)
            VTABLE_ADD_FUNC(locale_facet__Decref)
#endif
            );
    __ASM_VTABLE(time_get_short,
            VTABLE_ADD_FUNC(time_get_wchar_vector_dtor)
#if _MSVCP_VER >= 110
            VTABLE_ADD_FUNC(locale_facet__Incref)
            VTABLE_ADD_FUNC(locale_facet__Decref)
#endif
            VTABLE_ADD_FUNC(time_get_wchar_do_date_order)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_time)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_date)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_weekday)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_monthname)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_year)
            VTABLE_ADD_FUNC(time_get_wchar_do_get));
    __ASM_VTABLE(Concurrency_agent,
            VTABLE_ADD_FUNC(agent_vector_dtor)
            VTABLE_ADD_FUNC(agent_run_purecall));
__ASM_BLOCK_END

#endif /* _MSVCP_VER >= 100 && _MSVCP_VER <= 120 */
