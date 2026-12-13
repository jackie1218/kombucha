/*
 * Clean-room C++14/17 runtime extra exports for msvcp140.dll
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

#include <errno.h>
#include <limits.h>
#include <locale.h>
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

WINE_DEFAULT_DEBUG_CHANNEL(msvcp);

/* =========================================================================
 * External declarations from msvcp90 parent sources
 * ========================================================================= */

extern const vtable_ptr type_info_vtable;
extern const vtable_ptr exception_vtable;
extern const vtable_ptr runtime_error_vtable;
extern const vtable_ptr system_error_vtable;
extern const vtable_ptr _Facet_base_vtable;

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

typedef struct {
    DWORD flags;
    ULONG_PTR unknown;
    cs cs;
    DWORD thread_id;
    DWORD count;
} *_Mtx_t;

int __cdecl _Xtime_diff_to_millis(const xtime*);
int __cdecl _Mtx_trylock(_Mtx_t);
int __cdecl _Mtx_current_owns(_Mtx_t);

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
    _Yarn_wchar wdays;
    _Yarn_wchar wmonths;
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
void __thiscall locale_facet__Incref(locale_facet*);
locale_facet* __thiscall locale_facet__Decref(locale_facet*);
const locale_facet* __thiscall locale__Getfacet(const locale*, size_t);
size_t __thiscall locale_id_operator_size_t(locale_id*);

_Timevec* __thiscall _Timevec_ctor_timeptr(_Timevec*, void*);
_Locinfo* __thiscall _Locinfo_ctor(_Locinfo*);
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

extern locale_id numpunct_char_id;
extern locale_id numpunct_wchar_id;
extern locale_id numpunct_short_id;
char __thiscall numpunct_char_decimal_point(const numpunct_char*);
char __thiscall numpunct_char_thousands_sep(const numpunct_char*);
basic_string_char* __thiscall numpunct_char_grouping(const numpunct_char*, basic_string_char*);
wchar_t __thiscall numpunct_wchar_decimal_point(const numpunct_wchar*);
wchar_t __thiscall numpunct_wchar_thousands_sep(const numpunct_wchar*);
basic_string_char* __thiscall numpunct_wchar_grouping(const numpunct_wchar*, basic_string_char*);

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

#define INIT_BASIC_IOS_VTORDISP(basic_ios) ((int*)(basic_ios))[-1] = 0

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
 * 1. Filesystem & Win32 CRT Wrappers
 * ========================================================================= */

struct space_info {
    ULONGLONG capacity;
    ULONGLONG free;
    ULONGLONG available;
};

int __cdecl _Chmod(const WCHAR *path, int perms)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    DWORD attrs;

    TRACE("(%s %#o)\n", debugstr_w(path), perms);

    if (!path || !GetFileAttributesExW(path, GetFileExInfoStandard, &data))
        return -1;

    attrs = data.dwFileAttributes;
    if ((perms & 0222) == 0)
        attrs |= FILE_ATTRIBUTE_READONLY;
    else
        attrs &= ~FILE_ATTRIBUTE_READONLY;

    if (attrs == data.dwFileAttributes)
        return 0;

    return SetFileAttributesW(path, attrs) ? 0 : -1;
}

ULONGLONG __cdecl _Hard_links(const WCHAR *path)
{
    FILE_STANDARD_INFO info;
    HANDLE file;
    BOOL ok;

    TRACE("(%s)\n", debugstr_w(path));

    if (!path)
        return ~(ULONGLONG)0;

    file = CreateFileW(path, FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return ~(ULONGLONG)0;

    ok = GetFileInformationByHandleEx(file, FileStandardInfo, &info, sizeof(info));
    CloseHandle(file);
    return ok ? (ULONGLONG)info.NumberOfLinks : ~(ULONGLONG)0;
}

struct space_info* __cdecl MSVCP__Statvfs(struct space_info *ret, const WCHAR *path)
{
    ULARGE_INTEGER avail, total, free_bytes;

    TRACE("(%p %s)\n", ret, debugstr_w(path));

    if (!path || !GetDiskFreeSpaceExW(path, &avail, &total, &free_bytes))
    {
        ret->capacity = ~(ULONGLONG)0;
        ret->free = ~(ULONGLONG)0;
        ret->available = ~(ULONGLONG)0;
    }
    else
    {
        ret->capacity = total.QuadPart;
        ret->free = free_bytes.QuadPart;
        ret->available = avail.QuadPart;
    }
    return ret;
}

WCHAR* __cdecl _Symlink_get(WCHAR *dest, const WCHAR *src)
{
    TRACE("(%p %s)\n", dest, debugstr_w(src));
    if (dest)
        dest[0] = 0;
    return dest;
}

int __cdecl MSVCP__crtCompareStringEx(LPCWSTR locale, DWORD flags,
        LPCWSTR str1, int len1, LPCWSTR str2, int len2)
{
    TRACE("(%s %#lx %s %d %s %d)\n", debugstr_w(locale), flags,
            debugstr_wn(str1, len1), len1, debugstr_wn(str2, len2), len2);
    return CompareStringEx(locale, flags, str1, len1, str2, len2, NULL, NULL, 0);
}

BOOLEAN __cdecl MSVCP__crtCreateSymbolicLinkW(LPCWSTR symlink_name,
        LPCWSTR target_name, DWORD flags)
{
    TRACE("(%s %s %#lx)\n", debugstr_w(symlink_name), debugstr_w(target_name), flags);
    return CreateSymbolicLinkW(symlink_name, target_name, flags);
}

BOOL __cdecl MSVCP__crtGetFileInformationByHandleEx(HANDLE file,
        FILE_INFO_BY_HANDLE_CLASS info_class, void *info, DWORD size)
{
    TRACE("(%p %d %p %lu)\n", file, info_class, info, size);
    return GetFileInformationByHandleEx(file, info_class, info, size);
}

int __cdecl MSVCP__crtGetLocaleInfoEx(LPCWSTR locale, LCTYPE lctype,
        LPWSTR data, int count)
{
    TRACE("(%s %#lx %p %d)\n", debugstr_w(locale), lctype, data, count);
    return GetLocaleInfoEx(locale, lctype, data, count);
}

void __cdecl MSVCP__crtGetSystemTimePreciseAsFileTime(FILETIME *ft)
{
    TRACE("(%p)\n", ft);
    GetSystemTimePreciseAsFileTime(ft);
}

BOOL __cdecl MSVCP__crtInitOnceExecuteOnce(INIT_ONCE *init_once,
        PINIT_ONCE_FN init_fn, void *param, void **context)
{
    TRACE("(%p %p %p %p)\n", init_once, init_fn, param, context);
    return InitOnceExecuteOnce(init_once, init_fn, param, context);
}

BOOL __cdecl MSVCP__crtIsPackagedApp(void)
{
    TRACE("()\n");
    return FALSE;
}

int __cdecl MSVCP__crtLCMapStringEx(LPCWSTR locale, DWORD flags,
        LPCWSTR src, int src_len, LPWSTR dst, int dst_len)
{
    TRACE("(%s %#lx %s %d %p %d)\n", debugstr_w(locale), flags,
            debugstr_wn(src, src_len), src_len, dst, dst_len);
    return LCMapStringEx(locale, flags, src, src_len, dst, dst_len, NULL, NULL, 0);
}

BOOL __cdecl MSVCP__crtSetFileInformationByHandle(HANDLE file,
        FILE_INFO_BY_HANDLE_CLASS info_class, void *info, DWORD size)
{
    TRACE("(%p %d %p %lu)\n", file, info_class, info, size);
    return SetFileInformationByHandle(file, info_class, info, size);
}

void __cdecl MSVCP___set_stl_sync_api_mode(int mode)
{
    TRACE("(%d)\n", mode);
}

/* =========================================================================
 * 2. Thread / Mutex / Math / Wide-String Numeric Conversions
 * ========================================================================= */

#define THRD_SUCCESS  0
#define THRD_TIMEDOUT 2
#define THRD_BUSY     3

int __cdecl _Mtx_timedlock(_Mtx_t mtx, const xtime *xt)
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
    TRACE("(%s)\n", debugstr_a(msg));
    if (msg)
    {
        fputs(msg, stderr);
        fputc('\n', stderr);
    }
    abort();
}

void __cdecl _Thrd_exit(int res)
{
    TRACE("(%d)\n", res);
    _endthreadex(res);
}

double __cdecl _WStod(const wchar_t *buf, wchar_t **buf_end, LONG exp)
{
    double ret = wcstod(buf, buf_end);

    if (exp)
        ret *= pow(10.0, exp);
    return ret;
}

double __cdecl _WStodx(const wchar_t *buf, wchar_t **buf_end, LONG exp, int *err)
{
    int saved_errno = *_errno();
    double ret;

    *_errno() = 0;
    ret = _WStod(buf, buf_end, exp);
    if (*_errno())
    {
        if (err)
            *err = *_errno();
    }
    else
    {
        *_errno() = saved_errno;
        if (err)
            *err = 0;
    }
    return ret;
}

float __cdecl _WStof(const wchar_t *buf, wchar_t **buf_end, LONG exp)
{
    return (float)_WStod(buf, buf_end, exp);
}

float __cdecl _WStofx(const wchar_t *buf, wchar_t **buf_end, LONG exp, int *err)
{
    return (float)_WStodx(buf, buf_end, exp, err);
}

/* =========================================================================
 * 3. C++ Runtime Helpers (_Atexit, _MP_*, _Rng_abort, _Throw_Cpp_error,
 *    _Xoverflow_error, _ReportUnobservedException, CaptureCallstack,
 *    get_new_handler)
 * ========================================================================= */

void __cdecl MSVCP__Atexit(void (__cdecl *func)(void))
{
    TRACE("(%p)\n", func);
    if (func)
        atexit(func);
}

/* 5-limb base-2^32 multi-precision arithmetic used by std::linear_congruential_engine */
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
    TRACE("(%s)\n", debugstr_a(msg));
    if (msg)
    {
        fputs(msg, stderr);
        fputc('\n', stderr);
    }
    abort();
}

/* Local RTTI / C++ exception metadata for overflow_error and system_error */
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

void __cdecl Concurrency_details__ReportUnobservedException(void)
{
    TRACE("()\n");
    RaiseFailFastException(NULL, NULL, FAIL_FAST_GENERATE_EXCEPTION_ADDRESS);
    abort();
}

size_t __cdecl Concurrency_details_platform_CaptureCallstack(void **stack_data,
        size_t max_frames, size_t skip_frames)
{
    TRACE("(%p %Iu %Iu)\n", stack_data, max_frames, skip_frames);

    if (!stack_data || !max_frames)
        return 0;

    return RtlCaptureStackBackTrace((DWORD)(skip_frames + 1), (DWORD)max_frames, stack_data, NULL);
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

/* =========================================================================
 * 4. Utility Classes (_Facet_base, _Crt_new_delete, _Init_locks, _Iosb,
 *    _UShinit)
 * ========================================================================= */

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

DEFINE_THISCALL_WRAPPER(empty_struct_op_assign, 8)
void* __thiscall empty_struct_op_assign(void *this, const void *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    return this;
}

/* ?_Init_cnt@_UShinit@std@@0HA */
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
 * 5. _Yarn<wchar_t> and _Yarn<unsigned short> missing methods
 * ========================================================================= */

DEFINE_THISCALL_WRAPPER(_Yarn_wchar_ctor_cstr, 8)
_Yarn_wchar* __thiscall _Yarn_wchar_ctor_cstr(_Yarn_wchar *this, const wchar_t *str)
{
    TRACE("(%p %s)\n", this, debugstr_w(str));
    this->str = NULL;
    this->null_str = 0;
    return _Yarn_wchar_op_assign_cstr(this, str);
}

DEFINE_THISCALL_WRAPPER(_Yarn_wchar_copy_ctor, 8)
_Yarn_wchar* __thiscall _Yarn_wchar_copy_ctor(_Yarn_wchar *this, const _Yarn_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    this->str = NULL;
    this->null_str = 0;
    return _Yarn_wchar_op_assign_cstr(this, rhs ? rhs->str : NULL);
}

DEFINE_THISCALL_WRAPPER(_Yarn_wchar_op_assign, 8)
_Yarn_wchar* __thiscall _Yarn_wchar_op_assign(_Yarn_wchar *this, const _Yarn_wchar *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
        _Yarn_wchar_op_assign_cstr(this, rhs ? rhs->str : NULL);
    return this;
}

DEFINE_THISCALL_WRAPPER(_Yarn_wchar_empty, 4)
bool __thiscall _Yarn_wchar_empty(const _Yarn_wchar *this)
{
    TRACE("(%p)\n", this);
    return !this->str;
}

/* =========================================================================
 * 6. Stream Classes (basic_ios, basic_streambuf, basic_ostream,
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
 * 7. Locale / time_base / time_get<G> / num_get / num_put / static data
 * ========================================================================= */

/* Missing static locale::id & moneypunct::intl exports */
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

/* ?id@?$time_get@GV?$istreambuf_iterator@GU?$char_traits@G@std@@@std@@@std@@2V0locale@2@A */
locale_id time_get_short_id = { 0 };

/* Static digit tables exported from num_get::_Getffld / _Getffldx / _Getifld */
const char num_get__Getffld_src[] = "0123456789-+Ee";
const char num_get__Getffldx_src[] = "0123456789ABCDEFabcdef-+XxPp";
const char num_get__Getifld_src[] = "0123456789ABCDEFabcdef-+Xx";

/* time_base */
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

/* time_get<unsigned short> */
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

DEFINE_THISCALL_WRAPPER(_Locinfo__W_Gettnames, 8)
_Timevec* __thiscall _Locinfo__W_Gettnames(const _Locinfo *this, _Timevec *ret)
{
    TRACE("(%p %p)\n", this, ret);
    _Timevec_ctor_timeptr(ret, _W_Gettnames());
    return ret;
}

/* num_get::_Getffld (VC14 signature taking ios_base& and int* phex) */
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

/* num_put::_Fput (VC14 signature taking buf and count) */
static inline void put_char_iter(ostreambuf_iterator_char *iter, char ch)
{
    if (!iter->failed)
    {
        if (!iter->strbuf || basic_streambuf_char_sputc(iter->strbuf, ch) == EOF)
            iter->failed = TRUE;
    }
}

static inline void put_wchar_iter(ostreambuf_iterator_wchar *iter, wchar_t ch)
{
    if (!iter->failed)
    {
        if (!iter->strbuf || basic_streambuf_wchar_sputc(iter->strbuf, ch) == WEOF)
            iter->failed = TRUE;
    }
}

static void put_char_rep(ostreambuf_iterator_char *iter, char ch, size_t n)
{
    while (n--)
        put_char_iter(iter, ch);
}

static void put_wchar_rep(ostreambuf_iterator_wchar *iter, wchar_t ch, size_t n)
{
    while (n--)
        put_wchar_iter(iter, ch);
}

ostreambuf_iterator_char* __cdecl num_put_char__Fput_140(const num_put *this,
        ostreambuf_iterator_char *ret, ostreambuf_iterator_char dest,
        ios_base *base, char fill, const char *buf, size_t count)
{
    const numpunct_char *np;
    char dec_src = *localeconv()->decimal_point;
    char dec_dst = '.';
    size_t i, prefix = 0, pad = 0;
    int adjust = base->fmtfl & FMTFLAG_adjustfield;

    TRACE("(%p %p %p %d %.*s %Iu)\n", this, ret, base, fill, (int)count, buf, count);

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
        put_char_rep(&dest, fill, pad);

    for (i = 0; i < prefix; i++)
        put_char_iter(&dest, buf[i]);

    if (adjust == FMTFLAG_internal)
        put_char_rep(&dest, fill, pad);

    for (i = prefix; i < count; i++)
        put_char_iter(&dest, buf[i] == dec_src ? dec_dst : buf[i]);

    if (adjust == FMTFLAG_left)
        put_char_rep(&dest, fill, pad);

    *ret = dest;
    return ret;
}

static ostreambuf_iterator_wchar* num_put_wide__Fput_impl(const num_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest,
        ios_base *base, wchar_t fill, const char *buf, size_t count, BOOL is_wchar)
{
    const numpunct_wchar *np;
    const ctype_wchar *ct;
    char dec_src = *localeconv()->decimal_point;
    wchar_t dec_dst = '.';
    size_t i, prefix = 0, pad = 0;
    int adjust = base->fmtfl & FMTFLAG_adjustfield;

    TRACE("(%p %p %p %d %.*s %Iu)\n", this, ret, base, fill, (int)count, buf, count);

    np = (const numpunct_wchar*)locale__Getfacet(IOS_LOCALE(base),
            locale_id_operator_size_t(is_wchar ? &numpunct_wchar_id : &numpunct_short_id));
    if (np)
        dec_dst = numpunct_wchar_decimal_point(np);

    ct = is_wchar ? ctype_wchar_use_facet(IOS_LOCALE(base))
                  : ctype_short_use_facet(IOS_LOCALE(base));

    if (count > 0 && (buf[0] == '+' || buf[0] == '-'))
        prefix = 1;

    if (base->wide > 0 && (size_t)base->wide > count)
        pad = (size_t)base->wide - count;
    base->wide = 0;

    if (adjust != FMTFLAG_left && adjust != FMTFLAG_internal)
        put_wchar_rep(&dest, fill, pad);

    for (i = 0; i < prefix; i++)
        put_wchar_iter(&dest, ctype_wchar_widen_ch(ct, buf[i]));

    if (adjust == FMTFLAG_internal)
        put_wchar_rep(&dest, fill, pad);

    for (i = prefix; i < count; i++)
    {
        wchar_t ch = (buf[i] == dec_src) ? dec_dst : ctype_wchar_widen_ch(ct, buf[i]);
        put_wchar_iter(&dest, ch);
    }

    if (adjust == FMTFLAG_left)
        put_wchar_rep(&dest, fill, pad);

    *ret = dest;
    return ret;
}

ostreambuf_iterator_wchar* __cdecl num_put_wchar__Fput_140(const num_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest,
        ios_base *base, wchar_t fill, const char *buf, size_t count)
{
    return num_put_wide__Fput_impl(this, ret, dest, base, fill, buf, count, TRUE);
}

ostreambuf_iterator_wchar* __cdecl num_put_short__Fput_140(const num_put *this,
        ostreambuf_iterator_wchar *ret, ostreambuf_iterator_wchar dest,
        ios_base *base, wchar_t fill, const char *buf, size_t count)
{
    return num_put_wide__Fput_impl(this, ret, dest, base, fill, buf, count, FALSE);
}

/* =========================================================================
 * Vtables
 * ========================================================================= */

__ASM_BLOCK_BEGIN(msvcp140_extra_vtables)
    __ASM_VTABLE(overflow_error,
            VTABLE_ADD_FUNC(MSVCP_runtime_error_vector_dtor)
            VTABLE_ADD_FUNC(MSVCP_exception_what));
    __ASM_VTABLE(extra_time_base,
            VTABLE_ADD_FUNC(locale_facet_vector_dtor)
            VTABLE_ADD_FUNC(locale_facet__Incref)
            VTABLE_ADD_FUNC(locale_facet__Decref));
    __ASM_VTABLE(time_get_short,
            VTABLE_ADD_FUNC(time_get_wchar_vector_dtor)
            VTABLE_ADD_FUNC(locale_facet__Incref)
            VTABLE_ADD_FUNC(locale_facet__Decref)
            VTABLE_ADD_FUNC(time_get_wchar_do_date_order)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_time)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_date)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_weekday)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_monthname)
            VTABLE_ADD_FUNC(time_get_wchar_do_get_year)
            VTABLE_ADD_FUNC(time_get_wchar_do_get));
__ASM_BLOCK_END
