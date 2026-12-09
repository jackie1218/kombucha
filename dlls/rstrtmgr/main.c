/*
 * Restart Manager (rstrtmgr.dll)
 *
 * Copyright 2010 Louis Lenders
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
#include "winuser.h"
#include "winsvc.h"
#include "tlhelp32.h"
#include "rpc.h"
#include "restartmanager.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rstrtmgr);

#ifndef ENDSESSION_CLOSEAPP
#define ENDSESSION_CLOSEAPP 0x00000001
#endif

#define RM_MAX_SESSIONS      64
#define RM_MAX_RESERVE_HEAP  0x500000u /* 5 MiB */

enum rm_session_state
{
    RM_STATE_INIT     = 1,
    RM_STATE_SHUTDOWN = 2,
    RM_STATE_RESTART  = 3
};

struct rm_filter_entry
{
    RM_FILTER_ACTION action;
    RM_FILTER_TRIGGER trigger;
    WCHAR *str;
    RM_UNIQUE_PROCESS proc;
};

struct rm_tracked_app
{
    RM_PROCESS_INFO info;
    WCHAR *image_path;
    WCHAR *restart_cmdline;
    BOOL stopped_by_rm;
    BOOL restarted_by_rm;
    BOOL error_on_stop;
    BOOL error_on_restart;
    BOOL registered_for_restart;
};

struct rm_session_data
{
    LONG refcount;
    BOOL primary_alive;
    BYTE key[RM_SESSION_KEY_LEN];
    DWORD state;
    LONG cancelled;
    CRITICAL_SECTION lock;

    WCHAR **files;
    UINT file_count;
    UINT file_cap;

    RM_UNIQUE_PROCESS *procs;
    UINT proc_count;
    UINT proc_cap;

    WCHAR **services;
    UINT service_count;
    UINT service_cap;

    struct rm_filter_entry *filters;
    UINT filter_count;
    UINT filter_cap;

    struct rm_tracked_app *tracked;
    UINT tracked_count;
    UINT tracked_cap;
};

struct rm_handle_slot
{
    struct rm_session_data *session;
    BOOL is_primary;
};

static CRITICAL_SECTION rm_cs;
static CRITICAL_SECTION_DEBUG rm_cs_debug =
{
    0, 0, &rm_cs,
    { &rm_cs_debug.ProcessLocksList, &rm_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": rm_cs") }
};
static CRITICAL_SECTION rm_cs = { &rm_cs_debug, -1, 0, 0, 0, 0 };

static HANDLE rm_heap;
static BOOL rm_heap_private;
static struct rm_handle_slot rm_slots[RM_MAX_SESSIONS];

static void rm_ensure_heap_locked(void)
{
    if (!rm_heap)
        rm_heap = GetProcessHeap();
}

static void *rm_alloc(SIZE_T size)
{
    HANDLE h;
    EnterCriticalSection(&rm_cs);
    rm_ensure_heap_locked();
    h = rm_heap;
    LeaveCriticalSection(&rm_cs);
    return HeapAlloc(h, HEAP_ZERO_MEMORY, size ? size : 1);
}

static void *rm_realloc(void *ptr, SIZE_T size)
{
    HANDLE h;
    EnterCriticalSection(&rm_cs);
    rm_ensure_heap_locked();
    h = rm_heap;
    LeaveCriticalSection(&rm_cs);
    if (!ptr)
        return HeapAlloc(h, HEAP_ZERO_MEMORY, size ? size : 1);
    return HeapReAlloc(h, HEAP_ZERO_MEMORY, ptr, size ? size : 1);
}

static void rm_free(void *ptr)
{
    HANDLE h;
    if (!ptr)
        return;
    EnterCriticalSection(&rm_cs);
    h = rm_heap;
    LeaveCriticalSection(&rm_cs);
    if (h)
        HeapFree(h, 0, ptr);
}

static WCHAR *rm_strdup(const WCHAR *str)
{
    SIZE_T len;
    WCHAR *copy;
    if (!str)
        return NULL;
    len = wcslen(str) + 1;
    copy = rm_alloc(len * sizeof(WCHAR));
    if (copy)
        memcpy(copy, str, len * sizeof(WCHAR));
    return copy;
}

static void rm_free_tracked(struct rm_session_data *s)
{
    UINT i;
    for (i = 0; i < s->tracked_count; i++)
    {
        rm_free(s->tracked[i].image_path);
        rm_free(s->tracked[i].restart_cmdline);
    }
    rm_free(s->tracked);
    s->tracked = NULL;
    s->tracked_count = 0;
    s->tracked_cap = 0;
}

static void rm_release_session(struct rm_session_data *s)
{
    UINT i;
    if (!s)
        return;
    if (InterlockedDecrement(&s->refcount) != 0)
        return;

    for (i = 0; i < s->file_count; i++)
        rm_free(s->files[i]);
    rm_free(s->files);
    rm_free(s->procs);
    for (i = 0; i < s->service_count; i++)
        rm_free(s->services[i]);
    rm_free(s->services);
    for (i = 0; i < s->filter_count; i++)
        rm_free(s->filters[i].str);
    rm_free(s->filters);
    rm_free_tracked(s);
    DeleteCriticalSection(&s->lock);
    rm_free(s);
}

static DWORD rm_lookup_session(DWORD handle, BOOL require_primary, struct rm_session_data **out)
{
    struct rm_session_data *s;

    EnterCriticalSection(&rm_cs);
    if (handle >= RM_MAX_SESSIONS || !rm_slots[handle].session)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_INVALID_HANDLE;
    }
    if (require_primary && !rm_slots[handle].is_primary)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_SESSION_CREDENTIAL_CONFLICT;
    }
    s = rm_slots[handle].session;
    InterlockedIncrement(&s->refcount);
    LeaveCriticalSection(&rm_cs);

    *out = s;
    return ERROR_SUCCESS;
}

static BOOL filetime_is_zero(const FILETIME *ft)
{
    return ft->dwLowDateTime == 0 && ft->dwHighDateTime == 0;
}

static BOOL filetime_equal(const FILETIME *a, const FILETIME *b)
{
    return a->dwLowDateTime == b->dwLowDateTime && a->dwHighDateTime == b->dwHighDateTime;
}

static int hex_digit_val(WCHAR ch)
{
    if (ch >= L'0' && ch <= L'9') return ch - L'0';
    if (ch >= L'a' && ch <= L'f') return ch - L'a' + 10;
    if (ch >= L'A' && ch <= L'F') return ch - L'A' + 10;
    return -1;
}

static BOOL rm_grow_cap(UINT cur_cap, SIZE_T elem_size, UINT *out_cap)
{
    ULONGLONG max_by_size = (ULONGLONG)SIZE_MAX / elem_size;
    UINT max_elems = (max_by_size > UINT_MAX) ? UINT_MAX : (UINT)max_by_size;
    UINT new_cap;

    if (cur_cap >= max_elems)
        return FALSE;

    if (cur_cap == 0)
        new_cap = 8;
    else if (cur_cap > max_elems / 2)
        new_cap = max_elems;
    else
        new_cap = cur_cap * 2;

    if (new_cap <= cur_cap)
        return FALSE;
    *out_cap = new_cap;
    return TRUE;
}

static BOOL parse_session_key(const WCHAR *str, BYTE key[RM_SESSION_KEY_LEN])
{
    UINT i;
    if (!str)
        return FALSE;
    for (i = 0; i < RM_SESSION_KEY_LEN; i++)
    {
        int hi = hex_digit_val(str[2 * i]);
        int lo;
        if (hi < 0)
            return FALSE;
        lo = hex_digit_val(str[2 * i + 1]);
        if (lo < 0)
            return FALSE;
        key[i] = (BYTE)((hi << 4) | lo);
    }
    return str[CCH_RM_SESSION_KEY] == L'\0';
}

static void format_session_key(const BYTE key[RM_SESSION_KEY_LEN], WCHAR out[CCH_RM_SESSION_KEY + 1])
{
    static const WCHAR hex[] = L"0123456789abcdef";
    UINT i;

    memset(out, 0, (CCH_RM_SESSION_KEY + 1) * sizeof(WCHAR));
    for (i = 0; i < RM_SESSION_KEY_LEN; i++)
    {
        out[2 * i]     = hex[(key[i] >> 4) & 0x0f];
        out[2 * i + 1] = hex[key[i] & 0x0f];
    }
    out[CCH_RM_SESSION_KEY] = L'\0';
}

static const WCHAR *path_basename(const WCHAR *path)
{
    const WCHAR *p, *last = path;
    if (!path)
        return L"";
    for (p = path; *p; p++)
    {
        if (*p == L'\\' || *p == L'/')
            last = p + 1;
    }
    return last;
}

static WCHAR *normalize_full_path(const WCHAR *path)
{
    DWORD len = GetFullPathNameW(path, 0, NULL, NULL);
    DWORD len2;
    WCHAR *buf;

    if (!len || (ULONGLONG)len >= (ULONGLONG)SIZE_MAX / sizeof(WCHAR))
        return rm_strdup(path);
    buf = rm_alloc((SIZE_T)(len + 1) * sizeof(WCHAR));
    if (!buf)
        return NULL;
    len2 = GetFullPathNameW(path, len + 1, buf, NULL);
    if (!len2 || len2 >= len + 1)
    {
        rm_free(buf);
        return rm_strdup(path);
    }
    return buf;
}

static void copy_wstr_trunc(WCHAR *dst, SIZE_T dst_chars, const WCHAR *src)
{
    SIZE_T len;
    if (!dst || !dst_chars)
        return;
    if (!src)
    {
        dst[0] = L'\0';
        return;
    }
    len = wcslen(src);
    if (len >= dst_chars)
        len = dst_chars - 1;
    memcpy(dst, src, len * sizeof(WCHAR));
    dst[len] = L'\0';
}

struct enum_win_ctx
{
    DWORD pid;
    BOOL has_main_window;
    BOOL has_other_window;
    WCHAR title[CCH_RM_MAX_APP_NAME + 1];
};

static BOOL CALLBACK enum_proc_windows(HWND hwnd, LPARAM lparam)
{
    struct enum_win_ctx *ctx = (struct enum_win_ctx *)lparam;
    DWORD pid = 0;

    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->pid)
        return TRUE;

    if (IsWindowVisible(hwnd) && !GetWindow(hwnd, GW_OWNER))
    {
        ctx->has_main_window = TRUE;
        if (!ctx->title[0])
            GetWindowTextW(hwnd, ctx->title, ARRAY_SIZE(ctx->title));
    }
    else
    {
        ctx->has_other_window = TRUE;
    }
    return TRUE;
}

static BOOL CALLBACK close_proc_windows(HWND hwnd, LPARAM lparam)
{
    DWORD target_pid = (DWORD)lparam;
    DWORD pid = 0;
    DWORD_PTR res = 0;

    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != target_pid)
        return TRUE;

    if (SendMessageTimeoutW(hwnd, WM_QUERYENDSESSION, 0, ENDSESSION_CLOSEAPP,
                            SMTO_ABORTIFHUNG, 5000, &res) && res)
    {
        SendMessageTimeoutW(hwnd, WM_ENDSESSION, TRUE, ENDSESSION_CLOSEAPP,
                            SMTO_ABORTIFHUNG, 5000, &res);
    }
    return TRUE;
}

static BOOL process_has_module(DWORD pid, const WCHAR *file_path)
{
    HANDLE snap;
    MODULEENTRY32W me;
    BOOL found = FALSE;

    snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE)
        return FALSE;

    me.dwSize = sizeof(me);
    if (Module32FirstW(snap, &me))
    {
        do
        {
            if (!_wcsicmp(me.szExePath, file_path) || !_wcsicmp(me.szModule, file_path))
            {
                found = TRUE;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

static void apply_filters_to_app(const struct rm_session_data *s, struct rm_tracked_app *app,
                                 BOOL check_live_modules)
{
    UINT i;
    const WCHAR *base = app->image_path ? path_basename(app->image_path) : L"";

    app->info.AppStatus &= ~(RmStatusShutdownMasked | RmStatusRestartMasked);

    for (i = 0; i < s->filter_count; i++)
    {
        const struct rm_filter_entry *f = &s->filters[i];
        BOOL match = FALSE;

        switch (f->trigger)
        {
        case RmFilterTriggerFile:
            if (app->image_path && (!_wcsicmp(app->image_path, f->str) || !_wcsicmp(base, f->str)))
                match = TRUE;
            else if (check_live_modules && !app->stopped_by_rm &&
                     app->info.Process.dwProcessId >= 5 &&
                     process_has_module(app->info.Process.dwProcessId, f->str))
                match = TRUE;
            break;

        case RmFilterTriggerProcess:
            if (f->proc.dwProcessId == app->info.Process.dwProcessId &&
                (filetime_is_zero(&f->proc.ProcessStartTime) ||
                 filetime_equal(&f->proc.ProcessStartTime, &app->info.Process.ProcessStartTime)))
                match = TRUE;
            break;

        case RmFilterTriggerService:
            if (app->info.strServiceShortName[0] && !_wcsicmp(app->info.strServiceShortName, f->str))
                match = TRUE;
            break;

        default:
            break;
        }

        if (match)
        {
            if (f->action == RmNoShutdown)
                app->info.AppStatus |= RmStatusShutdownMasked;
            else if (f->action == RmNoRestart)
                app->info.AppStatus |= RmStatusRestartMasked;
        }
    }
}

static BOOL tracked_list_contains(const struct rm_tracked_app *list, UINT count,
                                  DWORD pid, const FILETIME *start_time, const WCHAR *svc_name)
{
    UINT i;
    for (i = 0; i < count; i++)
    {
        if (svc_name && svc_name[0])
        {
            if (list[i].info.ApplicationType == RmService &&
                !_wcsicmp(list[i].info.strServiceShortName, svc_name))
                return TRUE;
        }
        else
        {
            if (list[i].info.ApplicationType != RmService &&
                list[i].info.Process.dwProcessId == pid &&
                filetime_equal(&list[i].info.Process.ProcessStartTime, start_time))
                return TRUE;
        }
    }
    return FALSE;
}

static BOOL tracked_list_append(struct rm_tracked_app **list, UINT *count, UINT *cap,
                                const struct rm_tracked_app *item)
{
    if (*count >= *cap)
    {
        UINT new_cap;
        struct rm_tracked_app *new_list;
        if (!rm_grow_cap(*cap, sizeof(*new_list), &new_cap))
            return FALSE;
        new_list = rm_realloc(*list, (SIZE_T)new_cap * sizeof(*new_list));
        if (!new_list)
            return FALSE;
        *list = new_list;
        *cap = new_cap;
    }
    (*list)[(*count)++] = *item;
    return TRUE;
}

static void inspect_and_add_process(const struct rm_session_data *s,
                                    struct rm_tracked_app **list, UINT *count, UINT *cap,
                                    DWORD pid, const FILETIME *expected_start, BOOL check_start,
                                    const WCHAR *svc_short_name, const WCHAR *svc_display_name)
{
    HANDLE hproc;
    FILETIME create_time, exit_time, kernel_time, user_time;
    DWORD exit_code = 0, sid = 0, path_len = MAX_PATH;
    WCHAR path_buf[MAX_PATH * 2];
    WCHAR restart_buf[1024];
    DWORD restart_len = ARRAY_SIZE(restart_buf), restart_flags = 0;
    struct rm_tracked_app app;
    BOOL is_service = (svc_short_name && svc_short_name[0]);

    restart_buf[0] = L'\0';

    if (pid < 5)
        return;

    hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hproc)
        hproc = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!hproc)
        return;

    if (!GetProcessTimes(hproc, &create_time, &exit_time, &kernel_time, &user_time))
    {
        CloseHandle(hproc);
        return;
    }

    if (GetExitCodeProcess(hproc, &exit_code) && exit_code != STILL_ACTIVE)
    {
        CloseHandle(hproc);
        return;
    }

    if (check_start && expected_start && !filetime_is_zero(expected_start) &&
        !filetime_equal(&create_time, expected_start))
    {
        CloseHandle(hproc);
        return;
    }

    if (tracked_list_contains(*list, *count, pid, &create_time, svc_short_name))
    {
        CloseHandle(hproc);
        return;
    }

    memset(&app, 0, sizeof(app));
    app.info.Process.dwProcessId = pid;
    app.info.Process.ProcessStartTime = create_time;
    app.info.AppStatus = RmStatusRunning;

    path_len = ARRAY_SIZE(path_buf);
    if (QueryFullProcessImageNameW(hproc, 0, path_buf, &path_len))
        app.image_path = rm_strdup(path_buf);

    if (GetApplicationRestartSettings(hproc, restart_buf, &restart_len, &restart_flags) == S_OK)
    {
        app.registered_for_restart = TRUE;
        if (restart_buf[0])
            app.restart_cmdline = rm_strdup(restart_buf);
    }

    CloseHandle(hproc);

    if (ProcessIdToSessionId(pid, &sid))
        app.info.TSSessionID = sid;
    else
        app.info.TSSessionID = 0;

    if (is_service)
    {
        app.info.ApplicationType = RmService;
        copy_wstr_trunc(app.info.strServiceShortName, ARRAY_SIZE(app.info.strServiceShortName), svc_short_name);
        copy_wstr_trunc(app.info.strAppName, ARRAY_SIZE(app.info.strAppName),
                        (svc_display_name && svc_display_name[0]) ? svc_display_name : svc_short_name);
        app.info.bRestartable = TRUE;
    }
    else
    {
        const WCHAR *base = app.image_path ? path_basename(app.image_path) : L"";
        if (!_wcsicmp(base, L"explorer.exe"))
        {
            app.info.ApplicationType = RmExplorer;
            copy_wstr_trunc(app.info.strAppName, ARRAY_SIZE(app.info.strAppName), L"Windows Explorer");
        }
        else
        {
            struct enum_win_ctx wctx;
            memset(&wctx, 0, sizeof(wctx));
            wctx.pid = pid;
            EnumWindows(enum_proc_windows, (LPARAM)&wctx);
            if (wctx.has_main_window)
                app.info.ApplicationType = RmMainWindow;
            else if (wctx.has_other_window)
                app.info.ApplicationType = RmOtherWindow;
            else
                app.info.ApplicationType = RmUnknownApp;

            copy_wstr_trunc(app.info.strAppName, ARRAY_SIZE(app.info.strAppName),
                            wctx.title[0] ? wctx.title : base);
        }
        app.info.bRestartable = (app.info.ApplicationType != RmCritical);
    }

    apply_filters_to_app(s, &app, TRUE);

    if (!tracked_list_append(list, count, cap, &app))
    {
        rm_free(app.image_path);
        rm_free(app.restart_cmdline);
    }
}

static void build_affected_list_locked(struct rm_session_data *s,
                                       struct rm_tracked_app **out_list, UINT *out_count, UINT *out_cap,
                                       DWORD *out_reboot_reasons)
{
    struct rm_tracked_app *list = NULL;
    UINT count = 0, cap = 0, i;
    DWORD my_pid = GetCurrentProcessId();
    DWORD my_sid = 0;
    DWORD reasons = RmRebootReasonNone;

    ProcessIdToSessionId(my_pid, &my_sid);

    if (s->state >= RM_STATE_SHUTDOWN && s->tracked_count > 0)
    {
        for (i = 0; i < s->tracked_count; i++)
        {
            struct rm_tracked_app copy = s->tracked[i];
            copy.image_path = rm_strdup(s->tracked[i].image_path);
            copy.restart_cmdline = rm_strdup(s->tracked[i].restart_cmdline);
            apply_filters_to_app(s, &copy, !copy.stopped_by_rm);
            if (!tracked_list_append(&list, &count, &cap, &copy))
            {
                rm_free(copy.image_path);
                rm_free(copy.restart_cmdline);
            }
        }
    }
    else
    {
        /* 1. Registered processes */
        for (i = 0; i < s->proc_count; i++)
        {
            inspect_and_add_process(s, &list, &count, &cap,
                                    s->procs[i].dwProcessId, &s->procs[i].ProcessStartTime, TRUE,
                                    NULL, NULL);
        }

        /* 2. Registered files: scan running processes and loaded modules */
        if (s->file_count > 0)
        {
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            if (snap != INVALID_HANDLE_VALUE)
            {
                PROCESSENTRY32W pe;
                pe.dwSize = sizeof(pe);
                if (Process32FirstW(snap, &pe))
                {
                    do
                    {
                        HANDLE hproc;
                        WCHAR img[MAX_PATH * 2];
                        DWORD img_len = ARRAY_SIZE(img);
                        BOOL matched = FALSE;

                        if (pe.th32ProcessID < 5)
                            continue;

                        hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                        if (hproc)
                        {
                            if (QueryFullProcessImageNameW(hproc, 0, img, &img_len))
                            {
                                UINT fi;
                                for (fi = 0; fi < s->file_count; fi++)
                                {
                                    if (!_wcsicmp(img, s->files[fi]))
                                    {
                                        matched = TRUE;
                                        break;
                                    }
                                }
                            }
                            CloseHandle(hproc);
                        }

                        if (!matched)
                        {
                            UINT fi;
                            for (fi = 0; fi < s->file_count; fi++)
                            {
                                if (process_has_module(pe.th32ProcessID, s->files[fi]))
                                {
                                    matched = TRUE;
                                    break;
                                }
                            }
                        }

                        if (matched)
                        {
                            inspect_and_add_process(s, &list, &count, &cap,
                                                    pe.th32ProcessID, NULL, FALSE, NULL, NULL);
                        }
                    } while (Process32NextW(snap, &pe));
                }
                CloseHandle(snap);
            }
        }

        /* 3. Registered services */
        if (s->service_count > 0)
        {
            SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
            if (scm)
            {
                for (i = 0; i < s->service_count; i++)
                {
                    SC_HANDLE svc = OpenServiceW(scm, s->services[i], SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG);
                    if (svc)
                    {
                        SERVICE_STATUS_PROCESS ssp;
                        DWORD needed = 0;
                        if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, (BYTE *)&ssp, sizeof(ssp), &needed) &&
                            ssp.dwCurrentState == SERVICE_RUNNING && ssp.dwProcessId >= 5)
                        {
                            WCHAR disp_buf[CCH_RM_MAX_APP_NAME + 1] = { 0 };
                            DWORD cfg_needed = 0;
                            QueryServiceConfigW(svc, NULL, 0, &cfg_needed);
                            if (cfg_needed > 0)
                            {
                                QUERY_SERVICE_CONFIGW *cfg = rm_alloc(cfg_needed);
                                if (cfg && QueryServiceConfigW(svc, cfg, cfg_needed, &cfg_needed) && cfg->lpDisplayName)
                                    copy_wstr_trunc(disp_buf, ARRAY_SIZE(disp_buf), cfg->lpDisplayName);
                                rm_free(cfg);
                            }
                            inspect_and_add_process(s, &list, &count, &cap,
                                                    ssp.dwProcessId, NULL, FALSE,
                                                    s->services[i], disp_buf);
                        }
                        CloseServiceHandle(svc);
                    }
                }
                CloseServiceHandle(scm);
            }
        }
    }

    for (i = 0; i < count; i++)
    {
        if (list[i].info.Process.dwProcessId == my_pid)
            reasons |= RmRebootReasonDetectedSelf;
        if (list[i].info.ApplicationType != RmService && list[i].info.TSSessionID != my_sid)
            reasons |= RmRebootReasonSessionMismatch;
        if (list[i].info.ApplicationType == RmCritical)
            reasons |= RmRebootReasonCriticalProcess;
    }

    *out_list = list;
    *out_count = count;
    *out_cap = cap;
    *out_reboot_reasons = reasons;
}

static void free_tracked_array(struct rm_tracked_app *list, UINT count)
{
    UINT i;
    for (i = 0; i < count; i++)
    {
        rm_free(list[i].image_path);
        rm_free(list[i].restart_cmdline);
    }
    rm_free(list);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hinst);
    }
    else if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        UINT i;
        EnterCriticalSection(&rm_cs);
        for (i = 0; i < RM_MAX_SESSIONS; i++)
        {
            if (rm_slots[i].session)
            {
                struct rm_session_data *s = rm_slots[i].session;
                rm_slots[i].session = NULL;
                rm_slots[i].is_primary = FALSE;
                LeaveCriticalSection(&rm_cs);
                rm_release_session(s);
                EnterCriticalSection(&rm_cs);
            }
        }
        if (rm_heap_private && rm_heap)
        {
            HeapDestroy(rm_heap);
            rm_heap = NULL;
            rm_heap_private = FALSE;
        }
        LeaveCriticalSection(&rm_cs);
    }
    return TRUE;
}

/***********************************************************************
 * RmReserveHeap (rstrtmgr.@)
 */
DWORD WINAPI RmReserveHeap(DWORD cbSize)
{
    HANDLE h;

    TRACE("(%lu)\n", cbSize);

    if (cbSize == 0 || cbSize > RM_MAX_RESERVE_HEAP)
        return ERROR_BAD_ARGUMENTS;

    EnterCriticalSection(&rm_cs);
    if (rm_heap != NULL)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_ACCESS_DENIED;
    }

    h = HeapCreate(0, cbSize, 0);
    if (!h)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_CANNOT_MAKE;
    }

    rm_heap = h;
    rm_heap_private = TRUE;
    LeaveCriticalSection(&rm_cs);
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmStartSession (rstrtmgr.@)
 */
DWORD WINAPI RmStartSession(DWORD *pSessionHandle, DWORD dwSessionFlags, WCHAR strSessionKey[])
{
    struct rm_session_data *s;
    GUID guid;
    UINT slot;

    TRACE("(%p, %#lx, %p)\n", pSessionHandle, dwSessionFlags, strSessionKey);

    if (pSessionHandle)
        *pSessionHandle = ~0u;

    if (!pSessionHandle || !strSessionKey)
        return ERROR_BAD_ARGUMENTS;

    if (GetSystemMetrics(SM_CLEANBOOT) != 0)
        return ERROR_BAD_ENVIRONMENT;

    EnterCriticalSection(&rm_cs);
    rm_ensure_heap_locked();

    for (slot = 0; slot < RM_MAX_SESSIONS; slot++)
    {
        if (!rm_slots[slot].session)
            break;
    }
    if (slot >= RM_MAX_SESSIONS)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_MAX_SESSIONS_REACHED;
    }

    s = HeapAlloc(rm_heap, HEAP_ZERO_MEMORY, sizeof(*s));
    if (!s)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_OUTOFMEMORY;
    }

    s->refcount = 1;
    s->primary_alive = TRUE;
    s->state = RM_STATE_INIT;
    InitializeCriticalSection(&s->lock);

    UuidCreate(&guid);
    memcpy(s->key, &guid, RM_SESSION_KEY_LEN);
    format_session_key(s->key, strSessionKey);

    rm_slots[slot].session = s;
    rm_slots[slot].is_primary = TRUE;
    *pSessionHandle = slot;

    LeaveCriticalSection(&rm_cs);
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmJoinSession (rstrtmgr.@)
 */
DWORD WINAPI RmJoinSession(DWORD *pSessionHandle, const WCHAR strSessionKey[])
{
    BYTE key[RM_SESSION_KEY_LEN];
    struct rm_session_data *found = NULL;
    UINT i, slot;

    TRACE("(%p, %s)\n", pSessionHandle, debugstr_w(strSessionKey));

    if (pSessionHandle)
        *pSessionHandle = ~0u;

    if (!pSessionHandle || !strSessionKey)
        return ERROR_BAD_ARGUMENTS;

    if (GetSystemMetrics(SM_CLEANBOOT) != 0)
        return ERROR_BAD_ENVIRONMENT;

    if (!parse_session_key(strSessionKey, key))
        return ERROR_BAD_ARGUMENTS;

    EnterCriticalSection(&rm_cs);
    rm_ensure_heap_locked();

    for (i = 0; i < RM_MAX_SESSIONS; i++)
    {
        if (rm_slots[i].session && rm_slots[i].is_primary && rm_slots[i].session->primary_alive &&
            !memcmp(rm_slots[i].session->key, key, RM_SESSION_KEY_LEN))
        {
            found = rm_slots[i].session;
            break;
        }
    }

    if (!found)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_SESSION_CREDENTIAL_CONFLICT;
    }

    for (slot = 0; slot < RM_MAX_SESSIONS; slot++)
    {
        if (!rm_slots[slot].session)
            break;
    }
    if (slot >= RM_MAX_SESSIONS)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_MAX_SESSIONS_REACHED;
    }

    InterlockedIncrement(&found->refcount);
    rm_slots[slot].session = found;
    rm_slots[slot].is_primary = FALSE;
    *pSessionHandle = slot;

    LeaveCriticalSection(&rm_cs);
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmEndSession (rstrtmgr.@)
 */
DWORD WINAPI RmEndSession(DWORD dwSessionHandle)
{
    struct rm_session_data *s;

    TRACE("(%lu)\n", dwSessionHandle);

    EnterCriticalSection(&rm_cs);
    if (dwSessionHandle >= RM_MAX_SESSIONS || !rm_slots[dwSessionHandle].session)
    {
        LeaveCriticalSection(&rm_cs);
        return ERROR_INVALID_HANDLE;
    }

    s = rm_slots[dwSessionHandle].session;
    if (rm_slots[dwSessionHandle].is_primary)
        s->primary_alive = FALSE;
    rm_slots[dwSessionHandle].session = NULL;
    rm_slots[dwSessionHandle].is_primary = FALSE;
    LeaveCriticalSection(&rm_cs);

    rm_release_session(s);
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmRegisterResources (rstrtmgr.@)
 */
DWORD WINAPI RmRegisterResources(DWORD dwSessionHandle, UINT nFiles, LPCWSTR rgsFileNames[],
                                 UINT nApplications, RM_UNIQUE_PROCESS rgApplications[],
                                 UINT nServices, LPCWSTR rgsServiceNames[])
{
    struct rm_session_data *s;
    DWORD err;
    UINT i, j;

    TRACE("(%lu, %u, %p, %u, %p, %u, %p)\n", dwSessionHandle, nFiles, rgsFileNames,
          nApplications, rgApplications, nServices, rgsServiceNames);

    err = rm_lookup_session(dwSessionHandle, FALSE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    EnterCriticalSection(&s->lock);

    if (s->state != RM_STATE_INIT)
    {
        err = ERROR_REQUEST_OUT_OF_SEQUENCE;
        goto done;
    }

    if ((nFiles > 0 && !rgsFileNames) ||
        (nApplications > 0 && !rgApplications) ||
        (nServices > 0 && !rgsServiceNames))
    {
        err = ERROR_BAD_ARGUMENTS;
        goto done;
    }

    for (i = 0; i < nFiles; i++)
    {
        if (!rgsFileNames[i])
        {
            err = ERROR_BAD_ARGUMENTS;
            goto done;
        }
    }
    for (i = 0; i < nServices; i++)
    {
        if (!rgsServiceNames[i])
        {
            err = ERROR_BAD_ARGUMENTS;
            goto done;
        }
    }

    for (i = 0; i < nFiles; i++)
    {
        WCHAR *norm;
        BOOL dup = FALSE;

        if (!rgsFileNames[i][0])
            continue;
        norm = normalize_full_path(rgsFileNames[i]);
        if (!norm)
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        for (j = 0; j < s->file_count; j++)
        {
            if (!_wcsicmp(s->files[j], norm))
            {
                dup = TRUE;
                break;
            }
        }
        if (dup)
        {
            rm_free(norm);
            continue;
        }
        if (s->file_count >= s->file_cap)
        {
            UINT new_cap;
            WCHAR **new_arr;
            if (!rm_grow_cap(s->file_cap, sizeof(*new_arr), &new_cap))
            {
                rm_free(norm);
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            new_arr = rm_realloc(s->files, (SIZE_T)new_cap * sizeof(*new_arr));
            if (!new_arr)
            {
                rm_free(norm);
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            s->files = new_arr;
            s->file_cap = new_cap;
        }
        s->files[s->file_count++] = norm;
    }

    for (i = 0; i < nApplications; i++)
    {
        BOOL dup = FALSE;

        /* Silently skip PID < 5 (Idle / System) */
        if (rgApplications[i].dwProcessId < 5)
            continue;

        for (j = 0; j < s->proc_count; j++)
        {
            if (s->procs[j].dwProcessId == rgApplications[i].dwProcessId &&
                filetime_equal(&s->procs[j].ProcessStartTime, &rgApplications[i].ProcessStartTime))
            {
                dup = TRUE;
                break;
            }
        }
        if (dup)
            continue;

        if (s->proc_count >= s->proc_cap)
        {
            UINT new_cap;
            RM_UNIQUE_PROCESS *new_arr;
            if (!rm_grow_cap(s->proc_cap, sizeof(*new_arr), &new_cap))
            {
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            new_arr = rm_realloc(s->procs, (SIZE_T)new_cap * sizeof(*new_arr));
            if (!new_arr)
            {
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            s->procs = new_arr;
            s->proc_cap = new_cap;
        }
        s->procs[s->proc_count++] = rgApplications[i];
    }

    for (i = 0; i < nServices; i++)
    {
        BOOL dup = FALSE;
        WCHAR *copy;

        if (!rgsServiceNames[i][0])
            continue;

        for (j = 0; j < s->service_count; j++)
        {
            if (!_wcsicmp(s->services[j], rgsServiceNames[i]))
            {
                dup = TRUE;
                break;
            }
        }
        if (dup)
            continue;

        copy = rm_strdup(rgsServiceNames[i]);
        if (!copy)
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        if (s->service_count >= s->service_cap)
        {
            UINT new_cap;
            WCHAR **new_arr;
            if (!rm_grow_cap(s->service_cap, sizeof(*new_arr), &new_cap))
            {
                rm_free(copy);
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            new_arr = rm_realloc(s->services, (SIZE_T)new_cap * sizeof(*new_arr));
            if (!new_arr)
            {
                rm_free(copy);
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            s->services = new_arr;
            s->service_cap = new_cap;
        }
        s->services[s->service_count++] = copy;
    }

    err = ERROR_SUCCESS;

done:
    LeaveCriticalSection(&s->lock);
    rm_release_session(s);
    return err;
}

/***********************************************************************
 * RmGetList (rstrtmgr.@)
 */
DWORD WINAPI RmGetList(DWORD dwSessionHandle, UINT *pnProcInfoNeeded, UINT *pnProcInfo,
                       RM_PROCESS_INFO rgAffectedApps[], LPDWORD lpdwRebootReasons)
{
    struct rm_session_data *s;
    struct rm_tracked_app *list = NULL;
    UINT count = 0, cap = 0, i, to_copy;
    DWORD reasons = RmRebootReasonNone;
    DWORD err;

    TRACE("(%lu, %p, %p, %p, %p)\n", dwSessionHandle, pnProcInfoNeeded, pnProcInfo,
          rgAffectedApps, lpdwRebootReasons);

    err = rm_lookup_session(dwSessionHandle, TRUE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    if (!pnProcInfoNeeded || !pnProcInfo || !lpdwRebootReasons ||
        (*pnProcInfo != 0 && !rgAffectedApps))
    {
        rm_release_session(s);
        return ERROR_BAD_ARGUMENTS;
    }

    EnterCriticalSection(&s->lock);
    build_affected_list_locked(s, &list, &count, &cap, &reasons);
    LeaveCriticalSection(&s->lock);

    *pnProcInfoNeeded = count;
    *lpdwRebootReasons = reasons;

    if (*pnProcInfo < count)
    {
        to_copy = *pnProcInfo;
        for (i = 0; i < to_copy; i++)
            rgAffectedApps[i] = list[i].info;
        err = ERROR_MORE_DATA;
    }
    else
    {
        for (i = 0; i < count; i++)
            rgAffectedApps[i] = list[i].info;
        *pnProcInfo = count;
        err = ERROR_SUCCESS;
    }

    free_tracked_array(list, count);
    rm_release_session(s);
    return err;
}

static BOOL filter_matches_entry(const struct rm_filter_entry *e,
                                 RM_FILTER_TRIGGER trigger,
                                 LPCWSTR str, const RM_UNIQUE_PROCESS *proc)
{
    if (e->trigger != trigger)
        return FALSE;

    switch (trigger)
    {
    case RmFilterTriggerFile:
    case RmFilterTriggerService:
        return !_wcsicmp(e->str, str);

    case RmFilterTriggerProcess:
        if (e->proc.dwProcessId != proc->dwProcessId)
            return FALSE;
        return filetime_equal(&e->proc.ProcessStartTime, &proc->ProcessStartTime) ||
               filetime_is_zero(&e->proc.ProcessStartTime) ||
               filetime_is_zero(&proc->ProcessStartTime);

    default:
        return FALSE;
    }
}

static DWORD validate_filter_target(LPCWSTR strModuleName, const RM_UNIQUE_PROCESS *pProcess,
                                    LPCWSTR strServiceShortName,
                                    RM_FILTER_TRIGGER *out_trigger, LPCWSTR *out_str)
{
    int targets = 0;

    if (strModuleName) targets++;
    if (pProcess) targets++;
    if (strServiceShortName) targets++;

    if (targets != 1)
        return ERROR_BAD_ARGUMENTS;

    if (strModuleName)
    {
        if (!strModuleName[0])
            return ERROR_BAD_ARGUMENTS;
        *out_trigger = RmFilterTriggerFile;
        *out_str = strModuleName;
    }
    else if (strServiceShortName)
    {
        if (!strServiceShortName[0])
            return ERROR_BAD_ARGUMENTS;
        *out_trigger = RmFilterTriggerService;
        *out_str = strServiceShortName;
    }
    else
    {
        *out_trigger = RmFilterTriggerProcess;
        *out_str = NULL;
    }
    return ERROR_SUCCESS;
}

/***********************************************************************
 * RmAddFilter (rstrtmgr.@)
 */
DWORD WINAPI RmAddFilter(DWORD dwSessionHandle, LPCWSTR strModuleName, RM_UNIQUE_PROCESS *pProcess,
                         LPCWSTR strServiceShortName, RM_FILTER_ACTION FilterAction)
{
    struct rm_session_data *s;
    RM_FILTER_TRIGGER trigger;
    LPCWSTR str = NULL;
    DWORD err;
    UINT i;

    TRACE("(%lu, %s, %p, %s, %u)\n", dwSessionHandle, debugstr_w(strModuleName),
          pProcess, debugstr_w(strServiceShortName), FilterAction);

    err = rm_lookup_session(dwSessionHandle, TRUE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    err = validate_filter_target(strModuleName, pProcess, strServiceShortName, &trigger, &str);
    if (err != ERROR_SUCCESS || (FilterAction != RmNoRestart && FilterAction != RmNoShutdown))
    {
        rm_release_session(s);
        return ERROR_BAD_ARGUMENTS;
    }

    EnterCriticalSection(&s->lock);

    for (i = 0; i < s->filter_count; i++)
    {
        if (filter_matches_entry(&s->filters[i], trigger, str, pProcess))
        {
            s->filters[i].action = FilterAction;
            if (trigger == RmFilterTriggerProcess && !filetime_is_zero(&pProcess->ProcessStartTime))
                s->filters[i].proc.ProcessStartTime = pProcess->ProcessStartTime;
            err = ERROR_SUCCESS;
            goto done;
        }
    }

    if (s->filter_count >= s->filter_cap)
    {
        UINT new_cap;
        struct rm_filter_entry *new_arr;
        if (!rm_grow_cap(s->filter_cap, sizeof(*new_arr), &new_cap))
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        new_arr = rm_realloc(s->filters, (SIZE_T)new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        s->filters = new_arr;
        s->filter_cap = new_cap;
    }

    {
        struct rm_filter_entry *f = &s->filters[s->filter_count];
        memset(f, 0, sizeof(*f));
        f->action = FilterAction;
        f->trigger = trigger;
        if (str)
        {
            f->str = rm_strdup(str);
            if (!f->str)
            {
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
        }
        else
        {
            f->proc = *pProcess;
        }
        s->filter_count++;
    }

    err = ERROR_SUCCESS;

done:
    LeaveCriticalSection(&s->lock);
    rm_release_session(s);
    return err;
}

/***********************************************************************
 * RmRemoveFilter (rstrtmgr.@)
 */
DWORD WINAPI RmRemoveFilter(DWORD dwSessionHandle, LPCWSTR strModuleName, RM_UNIQUE_PROCESS *pProcess,
                            LPCWSTR strServiceShortName)
{
    struct rm_session_data *s;
    RM_FILTER_TRIGGER trigger;
    LPCWSTR str = NULL;
    DWORD err;
    UINT i;

    TRACE("(%lu, %s, %p, %s)\n", dwSessionHandle, debugstr_w(strModuleName),
          pProcess, debugstr_w(strServiceShortName));

    err = rm_lookup_session(dwSessionHandle, TRUE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    err = validate_filter_target(strModuleName, pProcess, strServiceShortName, &trigger, &str);
    if (err != ERROR_SUCCESS)
    {
        rm_release_session(s);
        return ERROR_BAD_ARGUMENTS;
    }

    EnterCriticalSection(&s->lock);

    err = ERROR_FILE_NOT_FOUND;
    for (i = 0; i < s->filter_count; i++)
    {
        if (filter_matches_entry(&s->filters[i], trigger, str, pProcess))
        {
            rm_free(s->filters[i].str);
            if (i + 1 < s->filter_count)
                memmove(&s->filters[i], &s->filters[i + 1],
                        (s->filter_count - i - 1) * sizeof(s->filters[0]));
            s->filter_count--;
            err = ERROR_SUCCESS;
            break;
        }
    }

    LeaveCriticalSection(&s->lock);
    rm_release_session(s);
    return err;
}

/***********************************************************************
 * RmGetFilterList (rstrtmgr.@)
 */
DWORD WINAPI RmGetFilterList(DWORD dwSessionHandle, PBYTE pbFilterBuf, DWORD cbFilterBuf,
                             LPDWORD cbFilterBufNeeded)
{
    const SIZE_T align = sizeof(void *);
    const SIZE_T hdr = sizeof(RM_FILTER_INFO);
    struct rm_session_data *s;
    SIZE_T total = 0, pos = 0;
    DWORD err;
    UINT i;

    TRACE("(%lu, %p, %lu, %p)\n", dwSessionHandle, pbFilterBuf, cbFilterBuf, cbFilterBufNeeded);

    err = rm_lookup_session(dwSessionHandle, TRUE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    if (!cbFilterBufNeeded || (cbFilterBuf != 0 && !pbFilterBuf))
    {
        rm_release_session(s);
        return ERROR_BAD_ARGUMENTS;
    }

    EnterCriticalSection(&s->lock);

    for (i = 0; i < s->filter_count; i++)
    {
        SIZE_T stride;
        if (s->filters[i].trigger == RmFilterTriggerFile ||
            s->filters[i].trigger == RmFilterTriggerService)
        {
            SIZE_T slen = wcslen(s->filters[i].str);
            SIZE_T str_bytes, raw;
            if (slen >= (SIZE_MAX - hdr - align) / sizeof(WCHAR))
            {
                err = ERROR_OUTOFMEMORY;
                goto done;
            }
            str_bytes = (slen + 1) * sizeof(WCHAR);
            raw = hdr + str_bytes;
            stride = (raw + align - 1) & ~(align - 1);
        }
        else
        {
            stride = hdr;
        }
        if (stride > (SIZE_T)MAXDWORD - total)
        {
            err = ERROR_OUTOFMEMORY;
            goto done;
        }
        total += stride;
    }

    *cbFilterBufNeeded = (DWORD)total;

    if ((SIZE_T)cbFilterBuf < total)
    {
        err = ERROR_MORE_DATA;
        goto done;
    }

    if (total == 0)
    {
        err = ERROR_SUCCESS;
        goto done;
    }

    for (i = 0; i < s->filter_count; i++)
    {
        RM_FILTER_INFO *entry = (RM_FILTER_INFO *)(pbFilterBuf + pos);
        SIZE_T stride;

        if (s->filters[i].trigger == RmFilterTriggerFile ||
            s->filters[i].trigger == RmFilterTriggerService)
        {
            SIZE_T raw = hdr + (wcslen(s->filters[i].str) + 1) * sizeof(WCHAR);
            stride = (raw + align - 1) & ~(align - 1);
        }
        else
        {
            stride = hdr;
        }

        memset(pbFilterBuf + pos, 0, stride);
        entry->FilterAction = s->filters[i].action;
        entry->FilterTrigger = s->filters[i].trigger;
        entry->cbNextOffset = (i == s->filter_count - 1) ? 0 : (DWORD)stride;

        if (s->filters[i].trigger == RmFilterTriggerFile)
        {
            LPWSTR dst = (LPWSTR)(pbFilterBuf + pos + hdr);
            wcscpy(dst, s->filters[i].str);
            entry->strFilename = dst;
        }
        else if (s->filters[i].trigger == RmFilterTriggerService)
        {
            LPWSTR dst = (LPWSTR)(pbFilterBuf + pos + hdr);
            wcscpy(dst, s->filters[i].str);
            entry->strServiceShortName = dst;
        }
        else
        {
            entry->Process = s->filters[i].proc;
        }

        pos += stride;
    }

    err = ERROR_SUCCESS;

done:
    LeaveCriticalSection(&s->lock);
    rm_release_session(s);
    return err;
}

/***********************************************************************
 * RmShutdown (rstrtmgr.@)
 */
DWORD WINAPI RmShutdown(DWORD dwSessionHandle, ULONG lActionFlags, RM_WRITE_STATUS_CALLBACK fnStatus)
{
    struct rm_session_data *s;
    struct rm_tracked_app *list = NULL;
    UINT count = 0, cap = 0, i;
    DWORD reasons = 0, err;
    DWORD my_pid = GetCurrentProcessId();
    BOOL has_critical = FALSE, has_fail = FALSE;

    TRACE("(%lu, %#lx, %p)\n", dwSessionHandle, lActionFlags, fnStatus);

    err = rm_lookup_session(dwSessionHandle, TRUE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    EnterCriticalSection(&s->lock);
    if (s->state != RM_STATE_INIT && s->state != RM_STATE_SHUTDOWN)
    {
        LeaveCriticalSection(&s->lock);
        rm_release_session(s);
        return ERROR_REQUEST_OUT_OF_SEQUENCE;
    }

    if (lActionFlags & ~(RmForceShutdown | RmShutdownOnlyRegistered))
    {
        LeaveCriticalSection(&s->lock);
        rm_release_session(s);
        return ERROR_BAD_ARGUMENTS;
    }

    InterlockedExchange(&s->cancelled, 0);
    build_affected_list_locked(s, &list, &count, &cap, &reasons);
    s->state = RM_STATE_SHUTDOWN;
    LeaveCriticalSection(&s->lock);

    if (fnStatus)
        fnStatus(8);

    if (InterlockedCompareExchange(&s->cancelled, 0, 0))
    {
        err = ERROR_CANCELLED;
        goto finish;
    }

    for (i = 0; i < count; i++)
    {
        struct rm_tracked_app *app = &list[i];

        if (InterlockedCompareExchange(&s->cancelled, 0, 0))
        {
            err = ERROR_CANCELLED;
            goto finish;
        }

        if (app->info.AppStatus & RmStatusShutdownMasked)
            continue;
        if (app->info.Process.dwProcessId == my_pid)
            continue;
        if (app->info.ApplicationType == RmCritical)
        {
            has_critical = TRUE;
            continue;
        }
        if ((lActionFlags & RmShutdownOnlyRegistered) && !app->registered_for_restart)
            continue;

        if (app->info.ApplicationType == RmService && app->info.strServiceShortName[0])
        {
            SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
            BOOL stopped = FALSE;
            if (scm)
            {
                SC_HANDLE svc = OpenServiceW(scm, app->info.strServiceShortName,
                                             SERVICE_STOP | SERVICE_QUERY_STATUS);
                if (svc)
                {
                    SERVICE_STATUS st;
                    if (ControlService(svc, SERVICE_CONTROL_STOP, &st))
                        stopped = TRUE;
                    CloseServiceHandle(svc);
                }
                CloseServiceHandle(scm);
            }
            if (stopped)
            {
                app->stopped_by_rm = TRUE;
                app->info.AppStatus = (app->info.AppStatus & ~RmStatusRunning) | RmStatusStopped;
            }
            else
            {
                app->error_on_stop = TRUE;
                app->info.AppStatus |= RmStatusErrorOnStop;
                has_fail = TRUE;
            }
        }
        else
        {
            DWORD access = SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION |
                           ((lActionFlags & RmForceShutdown) ? PROCESS_TERMINATE : 0);
            HANDLE hproc = OpenProcess(access, FALSE, app->info.Process.dwProcessId);
            FILETIME ct, et, kt, ut;
            BOOL same_proc = FALSE;
            BOOL stopped = FALSE;

            if (hproc)
            {
                if (GetProcessTimes(hproc, &ct, &et, &kt, &ut) &&
                    filetime_equal(&ct, &app->info.Process.ProcessStartTime))
                    same_proc = TRUE;
                else
                    stopped = TRUE; /* PID already exited or reused */
            }
            else
            {
                stopped = TRUE;
            }

            if (same_proc)
            {
                EnumWindows(close_proc_windows, (LPARAM)app->info.Process.dwProcessId);
                if (WaitForSingleObject(hproc, 5000) == WAIT_OBJECT_0)
                {
                    stopped = TRUE;
                }
                else if (lActionFlags & RmForceShutdown)
                {
                    if (GetProcessTimes(hproc, &ct, &et, &kt, &ut) &&
                        filetime_equal(&ct, &app->info.Process.ProcessStartTime) &&
                        TerminateProcess(hproc, 1) &&
                        WaitForSingleObject(hproc, 5000) == WAIT_OBJECT_0)
                        stopped = TRUE;
                }
            }
            if (hproc)
                CloseHandle(hproc);

            if (stopped)
            {
                app->stopped_by_rm = TRUE;
                app->info.AppStatus = (app->info.AppStatus & ~RmStatusRunning) | RmStatusStopped;
            }
            else
            {
                app->error_on_stop = TRUE;
                app->info.AppStatus |= RmStatusErrorOnStop;
                has_fail = TRUE;
            }
        }

        if (fnStatus)
        {
            UINT pct = 8 + ((i + 1) * 88) / count;
            if (pct > 96) pct = 96;
            fnStatus(pct);
        }
    }

    if (fnStatus)
        fnStatus(100);

    if (has_critical)
        err = ERROR_FAIL_NOACTION_REBOOT;
    else if (has_fail)
        err = ERROR_FAIL_SHUTDOWN;
    else
        err = ERROR_SUCCESS;

finish:
    EnterCriticalSection(&s->lock);
    rm_free_tracked(s);
    s->tracked = list;
    s->tracked_count = count;
    s->tracked_cap = cap;
    LeaveCriticalSection(&s->lock);

    rm_release_session(s);
    return err;
}

/***********************************************************************
 * RmRestart (rstrtmgr.@)
 */
DWORD WINAPI RmRestart(DWORD dwSessionHandle, DWORD dwRestartFlags, RM_WRITE_STATUS_CALLBACK fnStatus)
{
    static const UINT milestones[] = { 25, 50, 75, 100 };
    struct rm_session_data *s;
    DWORD err;
    UINT i;
    BOOL has_fail = FALSE;

    TRACE("(%lu, %#lx, %p)\n", dwSessionHandle, dwRestartFlags, fnStatus);

    err = rm_lookup_session(dwSessionHandle, TRUE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    EnterCriticalSection(&s->lock);
    if (s->state != RM_STATE_SHUTDOWN && s->state != RM_STATE_RESTART)
    {
        LeaveCriticalSection(&s->lock);
        rm_release_session(s);
        return ERROR_REQUEST_OUT_OF_SEQUENCE;
    }

    InterlockedExchange(&s->cancelled, 0);
    s->state = RM_STATE_RESTART;
    LeaveCriticalSection(&s->lock);

    if (fnStatus)
        fnStatus(milestones[0]);
    if (InterlockedCompareExchange(&s->cancelled, 0, 0))
    {
        rm_release_session(s);
        return ERROR_CANCELLED;
    }

    EnterCriticalSection(&s->lock);
    for (i = 0; i < s->tracked_count; i++)
    {
        struct rm_tracked_app *app = &s->tracked[i];

        if (InterlockedCompareExchange(&s->cancelled, 0, 0))
        {
            LeaveCriticalSection(&s->lock);
            rm_release_session(s);
            return ERROR_CANCELLED;
        }

        apply_filters_to_app(s, app, FALSE);
        if (!app->stopped_by_rm || !app->info.bRestartable || (app->info.AppStatus & RmStatusRestartMasked))
            continue;

        if (app->info.ApplicationType == RmService && app->info.strServiceShortName[0])
        {
            SC_HANDLE scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
            BOOL restarted = FALSE;
            if (scm)
            {
                SC_HANDLE svc = OpenServiceW(scm, app->info.strServiceShortName, SERVICE_START);
                if (svc)
                {
                    if (StartServiceW(svc, 0, NULL))
                        restarted = TRUE;
                    CloseServiceHandle(svc);
                }
                CloseServiceHandle(scm);
            }
            if (restarted)
            {
                app->restarted_by_rm = TRUE;
                app->info.AppStatus = (app->info.AppStatus & ~RmStatusStopped) | RmStatusRestarted;
            }
            else
            {
                app->error_on_restart = TRUE;
                app->info.AppStatus |= RmStatusErrorOnRestart;
                has_fail = TRUE;
            }
        }
        else if (app->image_path || app->restart_cmdline)
        {
            STARTUPINFOW si;
            PROCESS_INFORMATION pi;
            WCHAR *cmd = rm_strdup(app->restart_cmdline);

            memset(&si, 0, sizeof(si));
            si.cb = sizeof(si);
            memset(&pi, 0, sizeof(pi));

            if (CreateProcessW(app->image_path, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
            {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                app->restarted_by_rm = TRUE;
                app->info.AppStatus = (app->info.AppStatus & ~RmStatusStopped) | RmStatusRestarted;
            }
            else
            {
                app->error_on_restart = TRUE;
                app->info.AppStatus |= RmStatusErrorOnRestart;
                has_fail = TRUE;
            }
            rm_free(cmd);
        }
    }
    LeaveCriticalSection(&s->lock);

    for (i = 1; i < ARRAY_SIZE(milestones); i++)
    {
        if (InterlockedCompareExchange(&s->cancelled, 0, 0))
        {
            rm_release_session(s);
            return ERROR_CANCELLED;
        }
        if (fnStatus)
            fnStatus(milestones[i]);
    }

    rm_release_session(s);
    return has_fail ? ERROR_FAIL_RESTART : ERROR_SUCCESS;
}

/***********************************************************************
 * RmCancelCurrentTask (rstrtmgr.@)
 */
DWORD WINAPI RmCancelCurrentTask(DWORD dwSessionHandle)
{
    struct rm_session_data *s;
    DWORD err;

    TRACE("(%lu)\n", dwSessionHandle);

    err = rm_lookup_session(dwSessionHandle, FALSE, &s);
    if (err != ERROR_SUCCESS)
        return err;

    InterlockedExchange(&s->cancelled, 1);
    rm_release_session(s);
    return ERROR_SUCCESS;
}
