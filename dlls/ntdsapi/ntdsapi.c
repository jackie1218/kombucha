/*
 * Copyright (C) 2006 Dmitry Timoshkov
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
#include "windows.h"
#include "winerror.h"
#include "winuser.h"
#include "ntdsapi.h"
#include "winternl.h"
#include "inaddr.h"
#include "in6addr.h"
#include "ip2string.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdsapi);

#define DS_BIND_MAGIC 0x4453424e /* DSBN */
#define MAX_DS_HANDLES 64

static CRITICAL_SECTION ds_cs;
static CRITICAL_SECTION_DEBUG ds_cs_debug =
{
    0, 0, &ds_cs,
    { &ds_cs_debug.ProcessLocksList, &ds_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": ds_cs") }
};
static CRITICAL_SECTION ds_cs = { &ds_cs_debug, -1, 0, 0, 0, 0 };

struct ds_bind_entry
{
    DWORD magic;
    WCHAR controller[256];
    WCHAR domain[256];
    WCHAR annot[256];
    GUID inst_guid;
    ULONG timeout_ms;
};

static struct ds_bind_entry ds_handles[MAX_DS_HANDLES];

struct ds_password_creds
{
    WCHAR *user;
    ULONG user_len;
    WCHAR *domain;
    ULONG domain_len;
    WCHAR *password;
    ULONG password_len;
    ULONG flags;
};

static inline LPWSTR strdupAtoW(LPCSTR str)
{
    LPWSTR ret = NULL;
    DWORD len;

    if (!str) return ret;
    len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
    ret = malloc(len * sizeof(WCHAR));
    if (ret)
        MultiByteToWideChar(CP_ACP, 0, str, -1, ret, len);
    return ret;
}

static LPWSTR heap_strdupW(LPCWSTR str)
{
    SIZE_T bytes;
    LPWSTR ret;

    if (!str) return NULL;
    bytes = (wcslen(str) + 1) * sizeof(WCHAR);
    ret = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (ret)
        memcpy(ret, str, bytes);
    return ret;
}

static LPSTR heap_strdupA(LPCSTR str)
{
    SIZE_T bytes;
    LPSTR ret;

    if (!str) return NULL;
    bytes = strlen(str) + 1;
    ret = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (ret)
        memcpy(ret, str, bytes);
    return ret;
}

static struct ds_bind_entry *ds_lookup_locked(HANDLE h)
{
    ULONG_PTR idx = (ULONG_PTR)h - 0x5001;
    if (idx < MAX_DS_HANDLES && ds_handles[idx].magic == DS_BIND_MAGIC)
        return &ds_handles[idx];
    return NULL;
}

static BOOL ds_handle_valid(HANDLE h)
{
    BOOL ok;
    EnterCriticalSection(&ds_cs);
    ok = (ds_lookup_locked(h) != NULL);
    LeaveCriticalSection(&ds_cs);
    return ok;
}

static DWORD ds_bind_create(LPCWSTR controller, LPCWSTR domain, LPCWSTR annot, const GUID *inst_guid, HANDLE *out)
{
    ULONG_PTR i;

    if (!out)
        return ERROR_INVALID_PARAMETER;
    *out = NULL;

    EnterCriticalSection(&ds_cs);
    for (i = 0; i < MAX_DS_HANDLES; i++)
    {
        if (!ds_handles[i].magic)
        {
            memset(&ds_handles[i], 0, sizeof(ds_handles[i]));
            ds_handles[i].magic = DS_BIND_MAGIC;
            if (controller)
                wcsncpy(ds_handles[i].controller, controller, ARRAY_SIZE(ds_handles[i].controller) - 1);
            if (domain)
                wcsncpy(ds_handles[i].domain, domain, ARRAY_SIZE(ds_handles[i].domain) - 1);
            if (annot)
                wcsncpy(ds_handles[i].annot, annot, ARRAY_SIZE(ds_handles[i].annot) - 1);
            if (inst_guid)
                ds_handles[i].inst_guid = *inst_guid;
            *out = (HANDLE)(i + 0x5001);
            LeaveCriticalSection(&ds_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&ds_cs);
    return ERROR_NOT_ENOUGH_MEMORY;
}

/* Bind / UnBind */

DWORD WINAPI DsBindWithSpnExWWorker(LPCWSTR controller, LPCWSTR domain, void *auth_identity,
                                    LPCWSTR spn, DWORD flags, HANDLE *handle)
{
    TRACE("(%s, %s, %p, %s, 0x%lx, %p)\n",
          debugstr_w(controller), debugstr_w(domain), auth_identity, debugstr_w(spn), flags, handle);
    return ds_bind_create(controller, domain, spn, NULL, handle);
}

DWORD WINAPI DsBindWithSpnExW(LPCWSTR controller, LPCWSTR domain, void *auth_identity,
                              LPCWSTR spn, DWORD flags, HANDLE *handle)
{
    return DsBindWithSpnExWWorker(controller, domain, auth_identity, spn, flags, handle);
}

DWORD WINAPI DsBindWithSpnExA(LPCSTR controller, LPCSTR domain, void *auth_identity,
                              LPCSTR spn, DWORD flags, HANDLE *handle)
{
    LPWSTR ctrl_w = strdupAtoW(controller);
    LPWSTR dom_w = strdupAtoW(domain);
    LPWSTR spn_w = strdupAtoW(spn);
    DWORD ret = DsBindWithSpnExW(ctrl_w, dom_w, auth_identity, spn_w, flags, handle);
    free(spn_w);
    free(dom_w);
    free(ctrl_w);
    return ret;
}

DWORD WINAPI DsBindWithSpnW(LPCWSTR controller, LPCWSTR domain, void *auth_identity, LPCWSTR spn, HANDLE *handle)
{
    return DsBindWithSpnExW(controller, domain, auth_identity, spn, 0, handle);
}

DWORD WINAPI DsBindWithSpnA(LPCSTR controller, LPCSTR domain, void *auth_identity, LPCSTR spn, HANDLE *handle)
{
    return DsBindWithSpnExA(controller, domain, auth_identity, spn, 0, handle);
}

DWORD WINAPI DsBindWithCredW(LPCWSTR controller, LPCWSTR domain, void *auth_identity, HANDLE *handle)
{
    return DsBindWithSpnExW(controller, domain, auth_identity, NULL, 0, handle);
}

DWORD WINAPI DsBindWithCredA(LPCSTR controller, LPCSTR domain, void *auth_identity, HANDLE *handle)
{
    return DsBindWithSpnExA(controller, domain, auth_identity, NULL, 0, handle);
}

DWORD WINAPI DsBindW(LPCWSTR controller, LPCWSTR domain, HANDLE *handle)
{
    return DsBindWithSpnExW(controller, domain, NULL, NULL, 0, handle);
}

DWORD WINAPI DsBindA(LPCSTR controller, LPCSTR domain, HANDLE *handle)
{
    return DsBindWithSpnExA(controller, domain, NULL, NULL, 0, handle);
}

DWORD WINAPI DsBindByInstanceW(LPCWSTR server_name, LPCWSTR annotation, const GUID *inst_guid,
                               LPCWSTR dns_domain, void *auth_identity, LPCWSTR spn, DWORD flags, HANDLE *handle)
{
    TRACE("(%s, %s, %s, %s, %p, %s, 0x%lx, %p)\n",
          debugstr_w(server_name), debugstr_w(annotation), wine_dbgstr_guid(inst_guid),
          debugstr_w(dns_domain), auth_identity, debugstr_w(spn), flags, handle);
    return ds_bind_create(server_name, dns_domain, annotation, inst_guid, handle);
}

DWORD WINAPI DsBindByInstanceA(LPCSTR server_name, LPCSTR annotation, const GUID *inst_guid,
                               LPCSTR dns_domain, void *auth_identity, LPCSTR spn, DWORD flags, HANDLE *handle)
{
    LPWSTR srv_w = strdupAtoW(server_name);
    LPWSTR ann_w = strdupAtoW(annotation);
    LPWSTR dom_w = strdupAtoW(dns_domain);
    LPWSTR spn_w = strdupAtoW(spn);
    DWORD ret = DsBindByInstanceW(srv_w, ann_w, inst_guid, dom_w, auth_identity, spn_w, flags, handle);
    free(spn_w);
    free(dom_w);
    free(ann_w);
    free(srv_w);
    return ret;
}

DWORD WINAPI DsBindToISTGW(LPCWSTR site_name, HANDLE *handle)
{
    TRACE("(%s, %p)\n", debugstr_w(site_name), handle);
    return ds_bind_create(site_name, NULL, NULL, NULL, handle);
}

DWORD WINAPI DsBindToISTGA(LPCSTR site_name, HANDLE *handle)
{
    LPWSTR site_w = strdupAtoW(site_name);
    DWORD ret = DsBindToISTGW(site_w, handle);
    free(site_w);
    return ret;
}

DWORD WINAPI DsUnBindWWorker(HANDLE *phDS)
{
    struct ds_bind_entry *ent;

    TRACE("(%p)\n", phDS);
    if (!phDS || !*phDS)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&ds_cs);
    ent = ds_lookup_locked(*phDS);
    if (ent)
        memset(ent, 0, sizeof(*ent));
    LeaveCriticalSection(&ds_cs);
    *phDS = NULL;
    return NO_ERROR;
}

DWORD WINAPI DsUnBindW(HANDLE *phDS)
{
    return DsUnBindWWorker(phDS);
}

DWORD WINAPI DsUnBindA(HANDLE *phDS)
{
    return DsUnBindWWorker(phDS);
}

DWORD WINAPI DsBindingSetTimeout(HANDLE hDS, ULONG timeout_ms)
{
    struct ds_bind_entry *ent;

    TRACE("(%p, %lu)\n", hDS, timeout_ms);
    EnterCriticalSection(&ds_cs);
    ent = ds_lookup_locked(hDS);
    if (!ent)
    {
        LeaveCriticalSection(&ds_cs);
        return ERROR_INVALID_HANDLE;
    }
    ent->timeout_ms = timeout_ms;
    LeaveCriticalSection(&ds_cs);
    return ERROR_SUCCESS;
}

LPCWSTR WINAPI DsGetBindAddrW(HANDLE hDS)
{
    struct ds_bind_entry *ent;
    LPCWSTR ret = NULL;

    EnterCriticalSection(&ds_cs);
    ent = ds_lookup_locked(hDS);
    if (ent && ent->controller[0])
        ret = ent->controller;
    LeaveCriticalSection(&ds_cs);
    return ret;
}

LPCWSTR WINAPI DsGetBindAnnotW(HANDLE hDS)
{
    struct ds_bind_entry *ent;
    LPCWSTR ret = NULL;

    EnterCriticalSection(&ds_cs);
    ent = ds_lookup_locked(hDS);
    if (ent && ent->annot[0])
        ret = ent->annot;
    LeaveCriticalSection(&ds_cs);
    return ret;
}

const GUID *WINAPI DsGetBindInstGuid(HANDLE hDS)
{
    struct ds_bind_entry *ent;
    const GUID *ret = NULL;

    EnterCriticalSection(&ds_cs);
    ent = ds_lookup_locked(hDS);
    if (ent)
        ret = &ent->inst_guid;
    LeaveCriticalSection(&ds_cs);
    return ret;
}

/* Password Credentials */

DWORD WINAPI DsMakePasswordCredentialsWWorker(LPCWSTR user, LPCWSTR domain, LPCWSTR password, void **auth_identity)
{
    struct ds_password_creds *creds;

    TRACE("(%s, %s, %p, %p)\n", debugstr_w(user), debugstr_w(domain), password, auth_identity);
    if (!auth_identity)
        return ERROR_INVALID_PARAMETER;

    creds = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*creds));
    if (!creds)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (user)
    {
        creds->user = heap_strdupW(user);
        creds->user_len = (ULONG)wcslen(user);
    }
    if (domain)
    {
        creds->domain = heap_strdupW(domain);
        creds->domain_len = (ULONG)wcslen(domain);
    }
    if (password)
    {
        creds->password = heap_strdupW(password);
        creds->password_len = (ULONG)wcslen(password);
    }
    creds->flags = 2; /* SEC_WINNT_AUTH_IDENTITY_UNICODE */
    *auth_identity = creds;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsMakePasswordCredentialsW(LPCWSTR user, LPCWSTR domain, LPCWSTR password, void **auth_identity)
{
    return DsMakePasswordCredentialsWWorker(user, domain, password, auth_identity);
}

DWORD WINAPI DsMakePasswordCredentialsA(LPCSTR user, LPCSTR domain, LPCSTR password, void **auth_identity)
{
    LPWSTR u = strdupAtoW(user);
    LPWSTR d = strdupAtoW(domain);
    LPWSTR p = strdupAtoW(password);
    DWORD ret = DsMakePasswordCredentialsW(u, d, p, auth_identity);
    free(p);
    free(d);
    free(u);
    return ret;
}

void WINAPI DsFreePasswordCredentialsWorker(void *auth_identity)
{
    struct ds_password_creds *creds = auth_identity;

    TRACE("(%p)\n", auth_identity);
    if (!creds)
        return;
    HeapFree(GetProcessHeap(), 0, creds->user);
    HeapFree(GetProcessHeap(), 0, creds->domain);
    HeapFree(GetProcessHeap(), 0, creds->password);
    HeapFree(GetProcessHeap(), 0, creds);
}

void WINAPI DsFreePasswordCredentials(void *auth_identity)
{
    DsFreePasswordCredentialsWorker(auth_identity);
}

/* SPN Construction */

DWORD WINAPI DsMakeSpnW(LPCWSTR svc_class, LPCWSTR svc_name,
                        LPCWSTR inst_name, USHORT inst_port,
                        LPCWSTR ref, DWORD *spn_length, LPWSTR spn)
{
    DWORD new_spn_length;
    INT len;
    LPWSTR p;

    TRACE("(%s,%s,%s,%d,%s,%p,%p)\n", debugstr_w(svc_class),
          debugstr_w(svc_name), debugstr_w(inst_name), inst_port,
          debugstr_w(ref), spn_length, spn);

    if (!svc_class || !svc_name || !spn_length)
        return ERROR_INVALID_PARAMETER;

    new_spn_length = lstrlenW(svc_class) + 1 + 1;
    if (inst_name)
        new_spn_length += lstrlenW(inst_name);
    else
        new_spn_length += lstrlenW(svc_name);
    if (inst_port)
    {
        USHORT n = inst_port;
        new_spn_length += 1;
        do
        {
            n /= 10;
            new_spn_length++;
        } while (n != 0);
    }
    if (inst_name)
        new_spn_length += 1 + lstrlenW(svc_name);
    if (ref)
    {
        ULONG scope_id;
        IN6_ADDR ip6;
        IN_ADDR ip4;
        USHORT port;

        if (RtlIpv4StringToAddressExW(svc_name, TRUE, &ip4, &port) &&
                RtlIpv6StringToAddressExW(svc_name, &ip6, &scope_id, &port))
            ref = NULL;

        if (ref)
            new_spn_length += 1 + lstrlenW(ref);
    }

    if (*spn_length < new_spn_length)
    {
        *spn_length = new_spn_length;
        return ERROR_BUFFER_OVERFLOW;
    }
    *spn_length = new_spn_length;

    p = spn;
    len = lstrlenW(svc_class);
    memcpy(p, svc_class, len * sizeof(WCHAR));
    p += len;
    *p++ = '/';
    if (inst_name)
    {
        len = lstrlenW(inst_name);
        memcpy(p, inst_name, len * sizeof(WCHAR));
        p += len;
        *p = '\0';
    }
    else
    {
        len = lstrlenW(svc_name);
        memcpy(p, svc_name, len * sizeof(WCHAR));
        p += len;
        *p = '\0';
    }

    if (inst_port)
    {
        *p++ = ':';
        wsprintfW(p, L"%u", inst_port);
        p += lstrlenW(p);
    }

    if (inst_name)
    {
        *p++ = '/';
        len = lstrlenW(svc_name);
        memcpy(p, svc_name, len * sizeof(WCHAR));
        p += len;
        *p = '\0';
    }

    if (ref)
    {
        *p++ = '/';
        len = lstrlenW(ref);
        memcpy(p, ref, len * sizeof(WCHAR));
        p += len;
        *p = '\0';
    }

    TRACE("spn = %s\n", debugstr_w(spn));
    return ERROR_SUCCESS;
}

DWORD WINAPI DsMakeSpnA(LPCSTR svc_class, LPCSTR svc_name,
                        LPCSTR inst_name, USHORT inst_port,
                        LPCSTR ref, DWORD *spn_length, LPSTR spn)
{
    WCHAR *svc_classW, *svc_nameW, *inst_nameW, *refW, *spnW;
    DWORD len, lenW = 0, ret;

    svc_classW = strdupAtoW(svc_class);
    svc_nameW = strdupAtoW(svc_name);
    inst_nameW = strdupAtoW(inst_name);
    refW = strdupAtoW(ref);

    ret = DsMakeSpnW(svc_classW, svc_nameW, inst_nameW, inst_port, refW, &lenW, NULL);
    if (ret == ERROR_BUFFER_OVERFLOW)
    {
        spnW = malloc(lenW * sizeof(WCHAR));
        ret = DsMakeSpnW(svc_classW, svc_nameW, inst_nameW, inst_port, refW, &lenW, spnW);
        if (!ret)
        {
            len = WideCharToMultiByte(CP_ACP, 0, spnW, lenW, NULL, 0, NULL, NULL);
            if (len > *spn_length) ret = ERROR_BUFFER_OVERFLOW;
            else WideCharToMultiByte(CP_ACP, 0, spnW, lenW, spn, *spn_length, NULL, NULL);
            if (!len) ret = GetLastError();
            else *spn_length = len;
        }
        free(spnW);
    }
    free(refW);
    free(inst_nameW);
    free(svc_nameW);
    free(svc_classW);
    return ret;
}

DWORD WINAPI DsClientMakeSpnForTargetServerW(LPCWSTR class, LPCWSTR name, DWORD *buflen, LPWSTR buf)
{
    DWORD len;
    WCHAR *p;

    TRACE("(%s,%s,%p,%p)\n", debugstr_w(class), debugstr_w(name), buflen, buf);

    if (!class || !name || !buflen) return ERROR_INVALID_PARAMETER;

    len = lstrlenW(class) + 1 + lstrlenW(name) + 1;
    if (*buflen < len)
    {
        *buflen = len;
        return ERROR_BUFFER_OVERFLOW;
    }
    *buflen = len;

    memcpy(buf, class, lstrlenW(class) * sizeof(WCHAR));
    p = buf + lstrlenW(class);
    *p++ = '/';
    memcpy(p, name, lstrlenW(name) * sizeof(WCHAR));
    buf[len - 1] = 0;

    return ERROR_SUCCESS;
}

DWORD WINAPI DsClientMakeSpnForTargetServerA(LPCSTR class, LPCSTR name, DWORD *buflen, LPSTR buf)
{
    DWORD len, clen, nlen;

    TRACE("(%s,%s,%p,%p)\n", debugstr_a(class), debugstr_a(name), buflen, buf);
    if (!class || !name || !buflen) return ERROR_INVALID_PARAMETER;

    clen = (DWORD)strlen(class);
    nlen = (DWORD)strlen(name);
    len = clen + 1 + nlen + 1;
    if (*buflen < len)
    {
        *buflen = len;
        return ERROR_BUFFER_OVERFLOW;
    }
    *buflen = len;
    memcpy(buf, class, clen);
    buf[clen] = '/';
    memcpy(buf + clen + 1, name, nlen + 1);
    return ERROR_SUCCESS;
}

DWORD WINAPI DsGetSpnW(DS_SPN_NAME_TYPE serv_type, LPCWSTR serv_class, LPCWSTR serv_name,
                       USHORT inst_port, USHORT num_inst, LPCWSTR *inst_names,
                       const USHORT *inst_ports, DWORD *spn_count, LPWSTR **spns)
{
    WCHAR host[256];
    DWORD host_len = ARRAY_SIZE(host);
    DWORD count, i;
    LPWSTR *arr;

    TRACE("(%d, %s, %s, %u, %u, %p, %p, %p, %p)\n",
          serv_type, debugstr_w(serv_class), debugstr_w(serv_name), inst_port,
          num_inst, inst_names, inst_ports, spn_count, spns);

    if (!serv_class || !spn_count || !spns)
        return ERROR_INVALID_PARAMETER;

    *spn_count = 0;
    *spns = NULL;

    if (!GetComputerNameW(host, &host_len))
        wcscpy(host, L"localhost");

    count = num_inst ? num_inst : 1;
    arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(LPWSTR));
    if (!arr)
        return ERROR_NOT_ENOUGH_MEMORY;

    for (i = 0; i < count; i++)
    {
        LPCWSTR sname = serv_name ? serv_name : host;
        LPCWSTR iname = (num_inst && inst_names) ? inst_names[i] : NULL;
        USHORT port = (num_inst && inst_ports) ? inst_ports[i] : inst_port;
        DWORD len = 0;
        DWORD ret;

        ret = DsMakeSpnW(serv_class, sname, iname, port, NULL, &len, NULL);
        if (ret != ERROR_BUFFER_OVERFLOW && ret != ERROR_SUCCESS)
        {
            DsFreeSpnArrayW(i, arr);
            return ret;
        }
        arr[i] = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
        if (!arr[i])
        {
            DsFreeSpnArrayW(i, arr);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        DsMakeSpnW(serv_class, sname, iname, port, NULL, &len, arr[i]);
    }

    *spn_count = count;
    *spns = arr;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsGetSpnA(DS_SPN_NAME_TYPE serv_type, LPCSTR serv_class, LPCSTR serv_name,
                       USHORT inst_port, USHORT num_inst, LPCSTR *inst_names,
                       const USHORT *inst_ports, DWORD *spn_count, LPSTR **spns)
{
    char host[256];
    DWORD host_len = sizeof(host);
    DWORD count, i;
    LPSTR *arr;

    TRACE("(%d, %s, %s, %u, %u, %p, %p, %p, %p)\n",
          serv_type, debugstr_a(serv_class), debugstr_a(serv_name), inst_port,
          num_inst, inst_names, inst_ports, spn_count, spns);

    if (!serv_class || !spn_count || !spns)
        return ERROR_INVALID_PARAMETER;

    *spn_count = 0;
    *spns = NULL;

    if (!GetComputerNameA(host, &host_len))
        strcpy(host, "localhost");

    count = num_inst ? num_inst : 1;
    arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(LPSTR));
    if (!arr)
        return ERROR_NOT_ENOUGH_MEMORY;

    for (i = 0; i < count; i++)
    {
        LPCSTR sname = serv_name ? serv_name : host;
        LPCSTR iname = (num_inst && inst_names) ? inst_names[i] : NULL;
        USHORT port = (num_inst && inst_ports) ? inst_ports[i] : inst_port;
        DWORD len = 0;
        DWORD ret;

        ret = DsMakeSpnA(serv_class, sname, iname, port, NULL, &len, NULL);
        if (ret != ERROR_BUFFER_OVERFLOW && ret != ERROR_SUCCESS)
        {
            DsFreeSpnArrayA(i, arr);
            return ret;
        }
        arr[i] = HeapAlloc(GetProcessHeap(), 0, len);
        if (!arr[i])
        {
            DsFreeSpnArrayA(i, arr);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        DsMakeSpnA(serv_class, sname, iname, port, NULL, &len, arr[i]);
    }

    *spn_count = count;
    *spns = arr;
    return ERROR_SUCCESS;
}

void WINAPI DsFreeSpnArrayW(DWORD count, LPWSTR *spns)
{
    DWORD i;
    if (!spns) return;
    for (i = 0; i < count; i++)
        HeapFree(GetProcessHeap(), 0, spns[i]);
    HeapFree(GetProcessHeap(), 0, spns);
}

void WINAPI DsFreeSpnArrayA(DWORD count, LPSTR *spns)
{
    DWORD i;
    if (!spns) return;
    for (i = 0; i < count; i++)
        HeapFree(GetProcessHeap(), 0, spns[i]);
    HeapFree(GetProcessHeap(), 0, spns);
}

/* DsCrackNames & FreeNameResult */

DWORD WINAPI DsCrackNamesWWorker(HANDLE handle, DS_NAME_FLAGS flags, DS_NAME_FORMAT offered,
                                 DS_NAME_FORMAT desired, DWORD num, const WCHAR **names,
                                 PDS_NAME_RESULTW *result)
{
    PDS_NAME_RESULTW res;
    DWORD i;

    TRACE("(%p, 0x%x, %u, %u, %lu, %p, %p)\n", handle, flags, offered, desired, num, names, result);
    if (!result || (num && !names))
        return ERROR_INVALID_PARAMETER;
    if (!(flags & DS_NAME_FLAG_SYNTACTICAL_ONLY) && !ds_handle_valid(handle))
        return ERROR_INVALID_HANDLE;

    res = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*res));
    if (!res)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (num)
    {
        res->rItems = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, num * sizeof(DS_NAME_RESULT_ITEMW));
        if (!res->rItems)
        {
            HeapFree(GetProcessHeap(), 0, res);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        res->cItems = num;
        for (i = 0; i < num; i++)
        {
            if (offered == desired && names[i])
            {
                res->rItems[i].status = DS_NAME_NO_ERROR;
                res->rItems[i].pName = heap_strdupW(names[i]);
            }
            else if (flags & DS_NAME_FLAG_SYNTACTICAL_ONLY)
            {
                res->rItems[i].status = DS_NAME_ERROR_NO_SYNTACTICAL_MAPPING;
            }
            else
            {
                res->rItems[i].status = DS_NAME_ERROR_NOT_FOUND;
            }
        }
    }

    *result = res;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsCrackNamesW(HANDLE handle, DS_NAME_FLAGS flags, DS_NAME_FORMAT offered,
                           DS_NAME_FORMAT desired, DWORD num, const WCHAR **names,
                           PDS_NAME_RESULTW *result)
{
    return DsCrackNamesWWorker(handle, flags, offered, desired, num, names, result);
}

DWORD WINAPI DsCrackNamesA(HANDLE handle, DS_NAME_FLAGS flags, DS_NAME_FORMAT offered,
                           DS_NAME_FORMAT desired, DWORD num, const CHAR **names,
                           PDS_NAME_RESULTA *result)
{
    PDS_NAME_RESULTA res;
    DWORD i;

    TRACE("(%p, 0x%x, %u, %u, %lu, %p, %p)\n", handle, flags, offered, desired, num, names, result);
    if (!result || (num && !names))
        return ERROR_INVALID_PARAMETER;
    if (!(flags & DS_NAME_FLAG_SYNTACTICAL_ONLY) && !ds_handle_valid(handle))
        return ERROR_INVALID_HANDLE;

    res = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*res));
    if (!res)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (num)
    {
        res->rItems = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, num * sizeof(DS_NAME_RESULT_ITEMA));
        if (!res->rItems)
        {
            HeapFree(GetProcessHeap(), 0, res);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        res->cItems = num;
        for (i = 0; i < num; i++)
        {
            if (offered == desired && names[i])
            {
                res->rItems[i].status = DS_NAME_NO_ERROR;
                res->rItems[i].pName = heap_strdupA(names[i]);
            }
            else if (flags & DS_NAME_FLAG_SYNTACTICAL_ONLY)
            {
                res->rItems[i].status = DS_NAME_ERROR_NO_SYNTACTICAL_MAPPING;
            }
            else
            {
                res->rItems[i].status = DS_NAME_ERROR_NOT_FOUND;
            }
        }
    }

    *result = res;
    return ERROR_SUCCESS;
}

void WINAPI DsFreeNameResultWWorker(PDS_NAME_RESULTW result)
{
    DWORD i;
    if (!result) return;
    if (result->rItems)
    {
        for (i = 0; i < result->cItems; i++)
        {
            HeapFree(GetProcessHeap(), 0, result->rItems[i].pDomain);
            HeapFree(GetProcessHeap(), 0, result->rItems[i].pName);
        }
        HeapFree(GetProcessHeap(), 0, result->rItems);
    }
    HeapFree(GetProcessHeap(), 0, result);
}

void WINAPI DsFreeNameResultW(PDS_NAME_RESULTW result)
{
    DsFreeNameResultWWorker(result);
}

void WINAPI DsFreeNameResultA(PDS_NAME_RESULTA result)
{
    DWORD i;
    if (!result) return;
    if (result->rItems)
    {
        for (i = 0; i < result->cItems; i++)
        {
            HeapFree(GetProcessHeap(), 0, result->rItems[i].pDomain);
            HeapFree(GetProcessHeap(), 0, result->rItems[i].pName);
        }
        HeapFree(GetProcessHeap(), 0, result->rItems);
    }
    HeapFree(GetProcessHeap(), 0, result);
}

/* Free helpers */

void WINAPI DsFreeDomainControllerInfoWWorker(DWORD level, DWORD count, void *info)
{
    if (info) HeapFree(GetProcessHeap(), 0, info);
}
void WINAPI DsFreeDomainControllerInfoW(DWORD level, DWORD count, void *info) { DsFreeDomainControllerInfoWWorker(level, count, info); }
void WINAPI DsFreeDomainControllerInfoA(DWORD level, DWORD count, void *info) { DsFreeDomainControllerInfoWWorker(level, count, info); }
void WINAPI DsFreeSchemaGuidMapW(void *map) { if (map) HeapFree(GetProcessHeap(), 0, map); }
void WINAPI DsFreeSchemaGuidMapA(void *map) { DsFreeSchemaGuidMapW(map); }
void WINAPI DsFreeNgcKeyWorker(void *key) { if (key) HeapFree(GetProcessHeap(), 0, key); }
void WINAPI DsFreeNgcKey(void *key) { DsFreeNgcKeyWorker(key); }
void WINAPI DsFreeCloneDcResult(void *res) { if (res) HeapFree(GetProcessHeap(), 0, res); }
void WINAPI DsQuerySitesFree(void *info) { if (info) HeapFree(GetProcessHeap(), 0, info); }
void WINAPI DsReplicaFreeInfo(DWORD info_type, void *info) { if (info) HeapFree(GetProcessHeap(), 0, info); }

/* Logging (varargs/cdecl) */

BOOL WINAPIV DsLogEntry(DWORD flags, LPWSTR format, ...)
{
    TRACE("(0x%lx, %s, ...)\n", flags, debugstr_w(format));
    return TRUE;
}

/* Server / Account SPN / DC Info / Sites / Roles / Replication / Schema / NGC / Dsaop */

DWORD WINAPI DsServerRegisterSpnA(DS_SPN_WRITE_OP operation, LPCSTR svc_class, LPCSTR user_dn)
{
    FIXME("(%d, %s, %s) stub\n", operation, debugstr_a(svc_class), debugstr_a(user_dn));
    return ERROR_NO_SUCH_DOMAIN;
}

DWORD WINAPI DsServerRegisterSpnW(DS_SPN_WRITE_OP operation, LPCWSTR svc_class, LPCWSTR user_dn)
{
    FIXME("(%d, %s, %s) stub\n", operation, debugstr_w(svc_class), debugstr_w(user_dn));
    return ERROR_NO_SUCH_DOMAIN;
}

DWORD WINAPI DsWriteAccountSpnA(HANDLE hDS, DS_SPN_WRITE_OP op, LPCSTR acct, DWORD count, LPCSTR *spns)
{
    if (!ds_handle_valid(hDS)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DsWriteAccountSpnW(HANDLE hDS, DS_SPN_WRITE_OP op, LPCWSTR acct, DWORD count, LPCWSTR *spns)
{
    if (!ds_handle_valid(hDS)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DsGetDomainControllerInfoWWorker(HANDLE hDS, LPCWSTR domain, DWORD level, DWORD *count, void **info)
{
    if (!count || !info) return ERROR_INVALID_PARAMETER;
    *count = 0;
    *info = NULL;
    if (!ds_handle_valid(hDS)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI DsGetDomainControllerInfoW(HANDLE hDS, LPCWSTR domain, DWORD level, DWORD *count, void **info)
{
    return DsGetDomainControllerInfoWWorker(hDS, domain, level, count, info);
}

DWORD WINAPI DsGetDomainControllerInfoA(HANDLE hDS, LPCSTR domain, DWORD level, DWORD *count, void **info)
{
    if (!count || !info) return ERROR_INVALID_PARAMETER;
    *count = 0;
    *info = NULL;
    if (!ds_handle_valid(hDS)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

#define DS_STUB_1(name) \
DWORD WINAPI name(void *a1) { FIXME("(%p) stub\n", a1); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_2(name) \
DWORD WINAPI name(void *a1, void *a2) { FIXME("(%p, %p) stub\n", a1, a2); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_3(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3) { FIXME("(%p, %p, %p) stub\n", a1, a2, a3); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_4(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4) { FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_5(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5) { FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_6(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_7(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_8(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }
#define DS_STUB_9(name) \
DWORD WINAPI name(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9) { FIXME("(%p, %p, %p, %p, ...) stub\n", a1, a2, a3, a4); return ERROR_NOT_SUPPORTED; }

DS_STUB_7(DsAddCloneDCW)
DS_STUB_8(DsAddSidHistoryA)
DS_STUB_8(DsAddSidHistoryW)
DS_STUB_5(DsFinishDemotionW)
DS_STUB_4(DsInheritSecurityIdentityA)
DS_STUB_1(DsInitDemotionW)
DS_STUB_4(DsInheritSecurityIdentityW)
DS_STUB_3(DsListDomainsInSiteA)
DS_STUB_3(DsListDomainsInSiteW)
DS_STUB_3(DsListInfoForServerA)
DS_STUB_3(DsListInfoForServerW)
DS_STUB_2(DsListRolesA)
DS_STUB_2(DsListRolesW)
DS_STUB_4(DsListServersForDomainInSiteA)
DS_STUB_4(DsListServersForDomainInSiteW)
DS_STUB_3(DsListServersInSiteA)
DS_STUB_3(DsListServersInSiteW)
DS_STUB_2(DsListSitesA)
DS_STUB_2(DsListSitesW)
DS_STUB_4(DsMapSchemaGuidsA)
DS_STUB_4(DsMapSchemaGuidsW)
DS_STUB_6(DsQuerySitesByCostA)
DS_STUB_6(DsQuerySitesByCostW)
DS_STUB_4(DsReadNgcKeyA)
DS_STUB_4(DsReadNgcKeyW)
DS_STUB_4(DsReadNgcKeyWWorker)
DS_STUB_2(DsRemoveDsDomainA)
DS_STUB_2(DsRemoveDsDomainW)
DS_STUB_5(DsRemoveDsServerA)
DS_STUB_5(DsRemoveDsServerW)
DS_STUB_7(DsReplicaAddA)
DS_STUB_7(DsReplicaAddW)
DS_STUB_3(DsReplicaConsistencyCheck)
DS_STUB_4(DsReplicaDelA)
DS_STUB_4(DsReplicaDelW)
DS_STUB_4(DsReplicaDemotionW)
DS_STUB_9(DsReplicaGetInfo2W)
DS_STUB_5(DsReplicaGetInfoW)
DS_STUB_9(DsReplicaModifyA)
DS_STUB_9(DsReplicaModifyW)
DS_STUB_4(DsReplicaSyncA)
DS_STUB_6(DsReplicaSyncAllA)
DS_STUB_6(DsReplicaSyncAllW)
DS_STUB_4(DsReplicaSyncW)
DS_STUB_5(DsReplicaUpdateRefsA)
DS_STUB_5(DsReplicaUpdateRefsW)
DS_STUB_4(DsReplicaVerifyObjectsA)
DS_STUB_4(DsReplicaVerifyObjectsW)
DS_STUB_4(DsWriteNgcKeyA)
DS_STUB_4(DsWriteNgcKeyW)
DS_STUB_4(DsWriteNgcKeyWWorker)
DS_STUB_5(DsaopBind)
DS_STUB_6(DsaopBindWithCred)
DS_STUB_7(DsaopBindWithSpn)
DS_STUB_6(DsaopExecuteScript)
DS_STUB_4(DsaopPrepareScript)
DS_STUB_1(DsaopUnBind)
